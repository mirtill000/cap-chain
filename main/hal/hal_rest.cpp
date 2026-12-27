/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <M5PM1.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_sleep.h>
#include <esp_timer.h>

namespace {

constexpr char Tag[] = "HAL-REST";
// The buttons end it at once, but not the red one. The clock and the alarms are looked at every second.
constexpr std::uint64_t SliceUs = 250 * 1000;
// Short enough for who reads the motion sensor.
constexpr std::uint64_t MotionSliceUs = 90 * 1000;

bool resting               = false;
std::int64_t started_at    = 0;
std::int64_t slept_us      = 0;
std::uint32_t slices       = 0;
std::int64_t blocked_until = 0;

// In light sleep ESP-IDF disconnects every pin that is not told otherwise: the display would see false commands, the
// amplifier and the infrared LED would be free to turn on.
void keepPins()
{
    constexpr gpio_num_t Pins[] = {
        // I2C, display, amplifier, codec and infrared.
        GPIO_NUM_2,  GPIO_NUM_3,  GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_45, GPIO_NUM_46, GPIO_NUM_21,
        GPIO_NUM_38, GPIO_NUM_39, GPIO_NUM_40, GPIO_NUM_41, GPIO_NUM_42, GPIO_NUM_47, GPIO_NUM_48,
    };
    for (const auto pin : Pins) {
        gpio_sleep_sel_dis(pin);
    }
}

bool powerButtonPressed()
{
    auto* device = hal::internal::pmic();
    bool pressed = false;
    return device != nullptr && device->btnGetFlag(&pressed) == M5PM1_OK && pressed;
}

void leave()
{
    resting = false;
    if (!hal::internal::audioSetResting(false)) {
        ESP_LOGE(Tag, "the speaker did not come back");
    }
    const std::int64_t whole = std::max<std::int64_t>(1, esp_timer_get_time() - started_at);
    ESP_LOGI(Tag, "rested for %u s in %u parts, asleep %u%% of the time", static_cast<unsigned>(whole / 1000000),
             static_cast<unsigned>(slices), static_cast<unsigned>(slept_us * 100 / whole));
}

bool enter()
{
    if (!hal::internal::audioSetResting(true)) {
        return false;
    }
    static bool prepared = false;
    if (!prepared) {
        keepPins();
        hal::internal::buttonsEnableWake();
        prepared = esp_sleep_enable_gpio_wakeup() == ESP_OK;
    }
    // Forget the presses before now.
    powerButtonPressed();
    resting    = true;
    started_at = esp_timer_get_time();
    slept_us   = 0;
    slices     = 0;
    if (!prepared) {
        leave();
        return false;
    }
    ESP_LOGI(Tag, "resting");
    return true;
}

}  // namespace

void Hal::releaseWifi()
{
    if (!hal::internal::wifiScanIsRunning() && !hal::internal::wifiJoinIsRunning()) {
        hal::internal::wifiRelease();
    }
}

bool Hal::radioIsOn()
{
    return !hal::internal::wifiIsReleased() || hal::internal::bleIsRunning();
}

bool Hal::powerOff()
{
    auto* device = hal::internal::pmic();
    if (device == nullptr) {
        return false;
    }
    // Nothing may be on without the processor.
    setRgbColor(0, 0, 0);
    if (device->shutdown() != M5PM1_OK) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    return false;
}

bool hal::internal::isResting()
{
    return resting;
}

void Hal::rest(bool allowed)
{
    allowed = allowed && !_any_button_down && audio::quiet() && !hal::internal::audioIsCapturing() &&
              hal::internal::wifiIsReleased() && !hal::internal::bleIsRunning() && !hal::internal::backgroundIsBusy() &&
              !_ir_power_enabled && esp_timer_get_time() >= blocked_until &&
              // Sleeping would cut the USB port off.
              getPowerSource() == PowerSource::Battery;
    if (!allowed) {
        if (resting) {
            leave();
        }
        return;
    }
    if (!resting && !enter()) {
        // Not again at each cycle.
        blocked_until = esp_timer_get_time() + 60 * 1000 * 1000;
        return;
    }
    const std::int64_t before = esp_timer_get_time();
    esp_sleep_enable_timer_wakeup(hal::internal::imuIsAwake() ? MotionSliceUs : SliceUs);
    if (esp_light_sleep_start() != ESP_OK) {
        // A button is down, or something else is waiting.
        return;
    }
    slept_us += esp_timer_get_time() - before;
    ++slices;
    if (powerButtonPressed()) {
        hal::internal::powerButtonWoke();
    }
}
