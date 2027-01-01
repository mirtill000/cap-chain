/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"
#include "storage_migration.h"

#include <M5GFX.h>
#include <apps/common/splash/splash.h>
#include <assets/assets.h>
#include <M5IOE1.h>
#include <M5PM1.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_err.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <lgfx/v1/panel/Panel_LCD.hpp>
#include <lvgl.h>
#include <sdkconfig.h>
#include <algorithm>
#include <cassert>
#include <cstring>

#if !CONFIG_COMPILER_OPTIMIZATION_SIZE || !CONFIG_PM_ENABLE || !CONFIG_SPIRAM_XIP_FROM_PSRAM
#error \
    "sdkconfig.defaults has changed: delete sdkconfig.capitano (PlatformIO) or sdkconfig (idf.py), then build again. Your data on the device is not involved."
#endif

namespace {

constexpr char Tag[]                    = "HAL-DISP";
constexpr gpio_num_t LcdClockPin        = GPIO_NUM_15;
constexpr gpio_num_t LcdMosiPin         = GPIO_NUM_16;
constexpr gpio_num_t LcdChipSelectPin   = GPIO_NUM_45;
constexpr gpio_num_t LcdDataCommandPin  = GPIO_NUM_46;
constexpr std::uint8_t LcdResetPin      = M5IOE1_PIN_1;
constexpr std::uint8_t LcdPowerPin      = M5IOE1_PIN_12;
constexpr std::uint8_t BacklightPin     = M5IOE1_PIN_11;
constexpr std::uint8_t BacklightPwm     = M5IOE1_PWM_CH3;
constexpr int DisplayWidth              = 240;
constexpr int DisplayHeight             = 240;
constexpr int LcdWriteFrequencyHz       = 80 * 1000 * 1000;
constexpr std::size_t FrameBufferPixels = DisplayWidth * DisplayHeight;
// As in the first commands: from sleep to a steady picture, and between two changes.
constexpr std::uint32_t PanelSleepMs   = 120;
constexpr std::uint32_t PanelCommandMs = 5;
constexpr std::size_t FrameBufferBytes = FrameBufferPixels * sizeof(std::uint16_t);

class Jd9853Panel final : public lgfx::Panel_LCD {
public:
    void restart()
    {
        startWrite(true);
        command_list(getInitCommands(0));
        endWrite();
    }

protected:
    const std::uint8_t* getInitCommands(std::uint8_t list_number) const override
    {
        static constexpr std::uint8_t InitCommands[] = {
            0x01,
            0 + CMD_INIT_DELAY,
            20,
            0xDF,
            2,
            0x98,
            0x53,
            0xDE,
            1,
            0x00,
            0xB2,
            1,
            0x38,
            0xB7,
            4,
            0x00,
            0x29,
            0x00,
            0x51,
            0xBB,
            6,
            0x28,
            0x2F,
            0x55,
            0x73,
            0x63,
            0xF0,
            0xC0,
            2,
            0x22,
            0xA2,
            0xC1,
            1,
            0x12,
            0xC3,
            8,
            0x7D,
            0x08,
            0x08,
            0x0C,
            0xC2,
            0x72,
            0x22,
            0x88,
            0xC4,
            12,
            0x00,
            0x00,
            0xA0,
            0x79,
            0x0A,
            0x0B,
            0x16,
            0x79,
            0x0A,
            0x0B,
            0x16,
            0x82,
            0xC8,
            32,
            0x3F,
            0x29,
            0x23,
            0x20,
            0x27,
            0x2D,
            0x2A,
            0x2B,
            0x2A,
            0x28,
            0x25,
            0x17,
            0x12,
            0x0D,
            0x07,
            0x02,
            0x3F,
            0x29,
            0x23,
            0x20,
            0x27,
            0x2D,
            0x2A,
            0x2B,
            0x2A,
            0x28,
            0x25,
            0x17,
            0x12,
            0x0D,
            0x07,
            0x02,
            0xD0,
            5,
            0x04,
            0x04,
            0x6A,
            0x1C,
            0x03,
            0xD7,
            2,
            0x00,
            0x20,
            0xE6,
            1,
            0x10,
            0xDE,
            1,
            0x01,
            0xBB,
            1,
            0x04,
            0xD7,
            1,
            0x12,
            0xB7,
            5,
            0x03,
            0x13,
            0xE5,
            0x38,
            0x38,
            0xC1,
            3,
            0x14,
            0x15,
            0xC0,
            0xC2,
            2,
            0x06,
            0x3A,
            0xC4,
            2,
            0x72,
            0x12,
            0xBE,
            1,
            0x00,
            0xDE,
            1,
            0x00,
            0x35,
            1,
            0x00,
            0x36,
            1,
            0x00,
            0x3A,
            1,
            0x05,
            0x2A,
            4,
            0x00,
            0x00,
            0x00,
            0xEF,
            0x2B,
            4,
            0x00,
            0x00,
            0x00,
            0xEF,
            0x11,
            0 + CMD_INIT_DELAY,
            120,
            0x29,
            0 + CMD_INIT_DELAY,
            10,
            0xFF,
            0xFF,
        };
        return list_number == 0 ? InitCommands : nullptr;
    }

    std::uint8_t getColMod(std::uint8_t bits_per_pixel) const override
    {
        return bits_per_pixel > 16 ? 0x06 : 0x05;
    }
};

class ChainCaptainDisplay final : public lgfx::LGFX_Device {
public:
    void setSleep(bool asleep)
    {
        _panel.setSleep(asleep);
    }

    // The registers again, after the panel was without current. The bus is still there.
    void restart()
    {
        _panel.restart();
        invertDisplay(getInvert());
        setRotation(getRotation());
    }

    ChainCaptainDisplay()
    {
        auto bus_config       = _bus.config();
        bus_config.spi_host   = SPI2_HOST;
        bus_config.spi_mode   = 0;
        bus_config.freq_write = LcdWriteFrequencyHz;
        bus_config.freq_read  = 16 * 1000 * 1000;
        bus_config.pin_sclk   = LcdClockPin;
        bus_config.pin_mosi   = LcdMosiPin;
        bus_config.pin_miso   = GPIO_NUM_NC;
        bus_config.pin_dc     = LcdDataCommandPin;
        bus_config.spi_3wire  = true;
        // SPI2 is display-exclusive, and an asynchronous flush may finish from another task.
        bus_config.use_lock = false;
        _bus.config(bus_config);
        _panel.setBus(&_bus);

        auto panel_config            = _panel.config();
        panel_config.pin_cs          = LcdChipSelectPin;
        panel_config.pin_rst         = GPIO_NUM_NC;
        panel_config.pin_busy        = GPIO_NUM_NC;
        panel_config.memory_width    = DisplayWidth;
        panel_config.memory_height   = 320;
        panel_config.panel_width     = DisplayWidth;
        panel_config.panel_height    = DisplayHeight;
        panel_config.offset_x        = 0;
        panel_config.offset_y        = 0;
        panel_config.offset_rotation = 2;
        panel_config.readable        = false;
        panel_config.invert          = false;
        panel_config.rgb_order       = true;
        panel_config.bus_shared      = false;
        _panel.config(panel_config);

        setPanel(&_panel);
    }

    void beginPicture()
    {
        startWrite();
        setWindow(0, 0, DisplayWidth - 1, DisplayHeight - 1);
    }

    // The next part of the picture, in memory that DMA can read. It waits for the part before.
    void sendPart(const std::uint8_t* data, std::size_t size)
    {
        // The queue path keeps the S3's mandatory 32 KB SPI segments adjacent,
        // without the task delays used by M5GFX's regular large-DMA path.
        _bus.addDMAQueue(data, static_cast<std::uint32_t>(size));
        _bus.execDMAQueue();
    }

    void waitPart()
    {
        _bus.wait();
    }

    void endPicture()
    {
        waitDMA();
        endWrite();
    }

private:
    Jd9853Panel _panel;
    lgfx::Bus_SPI _bus;
};

ChainCaptainDisplay LcdDisplay;
lgfx::LGFX_Sprite LcdCanvas{&LcdDisplay};
void* LcdFrameBuffer = nullptr;
bool panel_powered   = true;

// Sends the pictures from a task on the other core: 11 ms each, in which the next one is already being made. The copy
// is in the large memory, that DMA does not read here: it goes through two small parts of the internal one in turn.
class PictureSender {
public:
    // Without memory for it the pictures are sent as before, by who draws them.
    bool start()
    {
        constexpr std::uint32_t StackSize = 3 * 1024;
        // Under the sound, and away from the main loop and the radio.
        constexpr UBaseType_t Priority = 4;
        constexpr BaseType_t Core      = 1;
        _copy = static_cast<std::uint8_t*>(heap_caps_aligned_alloc(64, FrameBufferBytes, MALLOC_CAP_SPIRAM));
        for (auto& part : _parts) {
            part =
                static_cast<std::uint8_t*>(heap_caps_aligned_alloc(4, PartBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
        }
        _idle = xSemaphoreCreateBinary();
        if (_copy != nullptr && _parts[0] != nullptr && _parts[1] != nullptr && _idle != nullptr) {
            xSemaphoreGive(_idle);
            if (xTaskCreatePinnedToCore([](void* self) { static_cast<PictureSender*>(self)->run(); }, "picture",
                                        StackSize, this, Priority, &_task, Core) == pdPASS) {
                return true;
            }
        }
        _task = nullptr;
        heap_caps_free(_copy);
        heap_caps_free(_parts[0]);
        heap_caps_free(_parts[1]);
        if (_idle != nullptr) {
            vSemaphoreDelete(_idle);
            _idle = nullptr;
        }
        return false;
    }

    void send(const void* picture)
    {
        if (_task == nullptr) {
            LcdDisplay.beginPicture();
            LcdDisplay.sendPart(static_cast<const std::uint8_t*>(picture), FrameBufferBytes);
            LcdDisplay.endPicture();
            return;
        }
        xSemaphoreTake(_idle, portMAX_DELAY);
        std::memcpy(_copy, picture, FrameBufferBytes);
        xTaskNotifyGive(_task);
    }

    // To be called before anything else is said to the panel.
    void wait()
    {
        if (_task != nullptr) {
            xSemaphoreTake(_idle, portMAX_DELAY);
            xSemaphoreGive(_idle);
        }
    }

private:
    static constexpr std::size_t PartRows  = 8;
    static constexpr std::size_t PartBytes = PartRows * DisplayWidth * sizeof(std::uint16_t);
    static_assert(FrameBufferBytes % PartBytes == 0);

    void run()
    {
        while (true) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            LcdDisplay.beginPicture();
            for (std::size_t at = 0; at < FrameBufferBytes; at += PartBytes) {
                // One is filled while the other one goes.
                auto* part = _parts[at / PartBytes % 2];
                std::memcpy(part, _copy + at, PartBytes);
                LcdDisplay.waitPart();
                LcdDisplay.sendPart(part, PartBytes);
            }
            LcdDisplay.endPicture();
            xSemaphoreGive(_idle);
        }
    }

    std::uint8_t* _copy     = nullptr;
    std::uint8_t* _parts[2] = {};
    SemaphoreHandle_t _idle = nullptr;
    TaskHandle_t _task      = nullptr;
};

PictureSender picture_sender;

bool setIoeOutput(M5IOE1* device, std::uint8_t pin, bool enabled)
{
    m5ioe1_err_t error = M5IOE1_OK;
    device->pinModeWithRes(pin, OUTPUT, &error);
    if (error != M5IOE1_OK || device->setDriveMode(pin, M5IOE1_DRIVE_PUSHPULL) != M5IOE1_OK) {
        return false;
    }
    device->digitalWriteWithRes(pin, enabled ? HIGH : LOW, &error);
    return error == M5IOE1_OK;
}

esp_err_t setDisplayDriveStrength()
{
    constexpr gpio_num_t DisplayPins[] = {LcdClockPin, LcdMosiPin, LcdChipSelectPin, LcdDataCommandPin};
    for (const auto pin : DisplayPins) {
        const auto error = gpio_set_drive_capability(pin, GPIO_DRIVE_CAP_3);
        if (error != ESP_OK) {
            return error;
        }
    }
    return ESP_OK;
}

// The whole screen, in internal memory: it is sent by DMA.
bool createCanvas()
{
    LcdFrameBuffer =
        heap_caps_aligned_alloc(CONFIG_LV_DRAW_BUF_ALIGN, FrameBufferBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (LcdFrameBuffer == nullptr) {
        ESP_LOGE(Tag, "display framebuffer needs %zu contiguous internal DMA bytes; largest block=%zu",
                 FrameBufferBytes, heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
        return false;
    }
    LcdCanvas.setColorDepth(lgfx::color_depth_t::rgb565_2Byte);
    LcdCanvas.setBuffer(LcdFrameBuffer, DisplayWidth, DisplayHeight);
    LcdCanvas.fillScreen(TFT_BLACK);
    return true;
}

}  // namespace

namespace hal::internal {

esp_err_t displayBlankBacklight()
{
    auto* ioe_device = ioe();
    if (ioe_device == nullptr || !setIoeOutput(ioe_device, BacklightPin, false) ||
        ioe_device->setPwmDuty(BacklightPwm, 0, false, false) != M5IOE1_OK) {
        ESP_LOGE(Tag, "failed to blank backlight before display init");
        return ESP_FAIL;
    }
    return ESP_OK;
}

static bool panelPowerOn(M5IOE1* device)
{
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!setIoeOutput(device, LcdPowerPin, true)) {
        ESP_LOGE(Tag, "failed to enable LCD power");
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!setIoeOutput(device, LcdResetPin, true)) {
        ESP_LOGE(Tag, "failed to release LCD reset");
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    return true;
}

bool displaySetPower(bool on)
{
    if (on == panel_powered) {
        return true;
    }
    auto* device = ioe();
    if (device == nullptr) {
        return false;
    }
    if (!on) {
        // Low, or the pins would give current to a panel that has none.
        gpio_set_level(LcdChipSelectPin, 0);
        gpio_set_level(LcdDataCommandPin, 0);
        panel_powered = false;
        return setIoeOutput(device, LcdResetPin, false) && setIoeOutput(device, LcdPowerPin, false);
    }
    gpio_set_level(LcdChipSelectPin, 1);
    gpio_set_level(LcdDataCommandPin, 1);
    if (!panelPowerOn(device)) {
        return false;
    }
    LcdDisplay.restart();
    panel_powered = true;
    return true;
}

esp_err_t displayInit()
{
    auto* ioe_device = ioe();
    if (ioe_device == nullptr || !setIoeOutput(ioe_device, LcdPowerPin, false) ||
        !setIoeOutput(ioe_device, LcdResetPin, false)) {
        ESP_LOGE(Tag, "failed to prepare LCD rails");
        return ESP_FAIL;
    }
    if (!panelPowerOn(ioe_device)) {
        return ESP_FAIL;
    }

    if (!LcdDisplay.init_without_reset(true)) {
        ESP_LOGE(Tag, "failed to initialize JD9853 through M5GFX");
        return ESP_FAIL;
    }
    if (const auto error = setDisplayDriveStrength(); error != ESP_OK) {
        ESP_LOGE(Tag, "failed to configure LCD GPIO drive strength: %s", esp_err_to_name(error));
        return error;
    }
    LcdDisplay.setRotation(GetHAL().getDisplayRotation());

    if (!createCanvas()) {
        ESP_LOGE(Tag, "failed to create the display buffer");
        return ESP_FAIL;
    }

    if (!picture_sender.start()) {
        ESP_LOGW(Tag, "no memory to send the pictures in the background");
    }

    ESP_LOGI(Tag, "display initialized");
    return ESP_OK;
}

}  // namespace hal::internal

bool Hal::setDisplayRenderer(DisplayRenderer renderer)
{
    _display_renderer = renderer;
    return _display_initialized;
}

lgfx::LGFX_Sprite& Hal::gfxCanvas()
{
    assert(_display_initialized && _display_renderer == DisplayRenderer::Gfx);
    return LcdCanvas;
}

void Hal::presentGfx()
{
    if (!_display_initialized || _display_renderer != DisplayRenderer::Gfx || _gfx_present_suppressed) {
        return;
    }

    if (_display_asleep) {
        _picture_waiting = true;
        return;
    }
    _busy_at = millis();
    picture_sender.send(LcdCanvas.getBuffer());
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    GetHAL().recordDisplayFrame();
#endif
}

void Hal::setGfxPresentSuppressed(bool suppressed)
{
    _gfx_present_suppressed = suppressed;
}

bool Hal::setBackLightBrightness(int brightness)
{
    const int previous    = _backlight_brightness;
    _backlight_brightness = std::clamp(brightness, 0, 100);
    if (_light_waiting || applyBackLight()) {
        return true;
    }
    _backlight_brightness = previous;
    return false;
}

bool Hal::applyBackLight()
{
    auto* device = hal::internal::ioe();
    // Without PWM the pin stays low, and the pin expander can sleep.
    return device != nullptr && device->setPwmDuty(BacklightPwm, static_cast<std::uint8_t>(_backlight_brightness),
                                                   false, _backlight_brightness > 0) == M5IOE1_OK;
}

void Hal::setDisplayAsleep(bool asleep)
{
    if (!_display_initialized || asleep == _display_asleep) {
        return;
    }
    hal::internal::endDeepRest();
    _display_asleep = asleep;
    // They would be seen in the dark.
    hal::internal::ledsSetDark(asleep);
    if (asleep) {
        // Dark before the panel loses its picture.
        _light_waiting = false;
        hal::internal::displayBlankBacklight();
        picture_sender.wait();
        LcdDisplay.setSleep(true);
        _display_slept_at = millis();
        return;
    }
    if (!panel_powered) {
        if (!hal::internal::displaySetPower(true) && !hal::internal::displaySetPower(true)) {
            ESP_LOGE(Tag, "the panel did not come back");
        }
        // It has already waited, and its picture is lost.
        _display_woke_at = millis() - PanelSleepMs;
        _picture_waiting = true;
    } else {
        if (const std::uint32_t slept = millis() - _display_slept_at; slept < PanelSleepMs) {
            vTaskDelay(pdMS_TO_TICKS(PanelSleepMs - slept));
        }
        LcdDisplay.setSleep(false);
        vTaskDelay(pdMS_TO_TICKS(PanelCommandMs));
        _display_woke_at = millis();
    }
    _light_waiting = true;
    if (_picture_waiting) {
        _picture_waiting = false;
        presentGfx();
    }
}

// The buttons are read in the meantime.
void Hal::updateDisplay(std::uint32_t now)
{
    if (!hal::internal::isDeepResting()) {
        hal::internal::ledsCheck();
    }
    if (!_light_waiting) {
        return;
    }
    _busy_at = now;
    if (now - _display_woke_at >= PanelSleepMs) {
        _light_waiting = false;
        applyBackLight();
    }
}

bool Hal::setDisplayRotation(int rotation)
{
    if (!_display_initialized || rotation < 0 || rotation > 3) {
        return false;
    }

    picture_sender.wait();
    LcdDisplay.setRotation(rotation);
    _display_rotation = rotation;
    return true;
}

void Hal::migrateOldStorage()
{
    bool shown = false;
    hal::internal::migrateStorage(fileSystemPath().c_str(), [this, &shown](int percent) {
        // The splash is drawn with the backlight off and must not be interrupted here.
        if (!shown) {
            shown = true;
            setBackLightBrightness(_device_settings.backlightBrightness);
        }
        splash::drawProgress(gfxCanvas(), "Moving your data, keep it on", percent);
        presentGfx();
    });
    if (shown) {
        // Keep the configured brightness: the launcher fades up to it.
        hal::internal::displayBlankBacklight();
        showBootSplash();
    }
}

void Hal::showBootSplash()
{
    if (!_display_initialized || _display_renderer != DisplayRenderer::Gfx) {
        return;
    }

    splash::draw(gfxCanvas(), 0.0F, otaCurrentVersion());
    presentGfx();
}
