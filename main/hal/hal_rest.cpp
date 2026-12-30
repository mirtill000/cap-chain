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
// After this time everything that can be off is off. The red button is then looked at less often, so that the power
// chip can sleep too: it needs a second without messages. The other buttons still end it at once.
constexpr std::int64_t DeepAfterUs   = 5LL * 60 * 1000 * 1000;
constexpr std::uint64_t DeepSliceUs  = 1000 * 1000;
constexpr std::int64_t DeepRedPollUs = 3 * 1000 * 1000;

bool resting               = false;
std::int64_t started_at    = 0;
std::int64_t slept_us      = 0;
std::uint32_t slices       = 0;
std::int64_t blocked_until = 0;
bool deep                  = false;
bool deep_refused          = false;
std::int64_t red_polled_at = 0;

// The panel and the codec: without current in a deep rest, when their pins must be disconnected.
constexpr gpio_num_t PoweredPins[] = {
    GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_45, GPIO_NUM_46, GPIO_NUM_38, GPIO_NUM_39, GPIO_NUM_40, GPIO_NUM_41, GPIO_NUM_42,
};

void keepPoweredPins(bool keep)
{
    for (const auto pin : PoweredPins) {
        keep ? gpio_sleep_sel_dis(pin) : gpio_sleep_sel_en(pin);
    }
}

// In light sleep ESP-IDF disconnects every pin that is not told otherwise: the display would see false commands, the
// amplifier and the infrared LED would be free to turn on.
void keepPins()
{
    constexpr gpio_num_t Pins[] = {
        // I2C, amplifier and infrared.
        GPIO_NUM_2, GPIO_NUM_3, GPIO_NUM_21, GPIO_NUM_47, GPIO_NUM_48,
    };
    for (const auto pin : Pins) {
        gpio_sleep_sel_dis(pin);
    }
    keepPoweredPins(true);
}

bool powerButtonPressed()
{
    auto* device = hal::internal::pmic();
    bool pressed = false;
    return device != nullptr && device->btnGetFlag(&pressed) == M5PM1_OK && pressed;
}

void enterDeep()
{
    // The last values, before the chips sleep.
    GetHAL().getBatteryVoltage();
    if (hal::internal::audioSetPower(false) && hal::internal::displaySetPower(false) &&
        hal::internal::chipsSetIdle(true)) {
        keepPoweredPins(false);
        deep          = true;
        red_polled_at = esp_timer_get_time();
        ESP_LOGI(Tag, "deep rest");
        return;
    }
    // The panel and the codec come back when they are used.
    ESP_LOGW(Tag, "no deep rest");
    hal::internal::chipsSetIdle(false);
    deep_refused = true;
}

void leave()
{
    hal::internal::endDeepRest();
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
        prepared = esp_sleep_enable_gpio_wakeup() == ESP_OK;
    }
    // Forget the presses before now.
    powerButtonPressed();
    resting      = true;
    started_at   = esp_timer_get_time();
    slept_us     = 0;
    slices       = 0;
    deep_refused = false;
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
    if (!hal::internal::wifiScanIsRunning() && !hal::internal::wifiJoinIsRunning() && !hal::internal::linkIsRunning()) {
        hal::internal::wifiRelease();
    }
}

bool Hal::radioIsOn()
{
    return !hal::internal::wifiIsReleased() || hal::internal::bleIsRunning();
}

bool Hal::powerOff()
{
    hal::internal::endDeepRest();
    auto* device = hal::internal::pmic();
    if (device == nullptr) {
        return false;
    }
    // Nothing may be on without the processor.
    hal::internal::ledsSetDark(true);
    if (device->shutdown() == M5PM1_OK) {
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    // Still here.
    hal::internal::ledsSetDark(_display_asleep);
    return false;
}

bool hal::internal::isDeepResting()
{
    return deep;
}

void hal::internal::endDeepRest()
{
    if (!deep) {
        return;
    }
    deep = false;
    keepPoweredPins(true);
    if (!chipsSetIdle(false) && !chipsSetIdle(false)) {
        ESP_LOGW(Tag, "the chips may still sleep");
    }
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
    const bool moving         = hal::internal::imuIsAwake();
    if (deep && moving) {
        leave();
        return;
    }
    if (!deep && !deep_refused && !moving && before - started_at >= DeepAfterUs) {
        enterDeep();
    }
    hal::internal::buttonsEnableWake();
    esp_sleep_enable_timer_wakeup(moving ? MotionSliceUs : (deep ? DeepSliceUs : SliceUs));
    if (esp_light_sleep_start() != ESP_OK) {
        // A button is down, or something else is waiting.
        return;
    }
    slept_us += esp_timer_get_time() - before;
    ++slices;
    if (deep) {
        if (esp_timer_get_time() - red_polled_at < DeepRedPollUs) {
            return;
        }
        red_polled_at = esp_timer_get_time();
        // All together, while the power chip is awake.
        hal::internal::refreshPowerSource();
        hal::internal::forgetTime();
        hal::internal::ledsCheck();
    }
    if (powerButtonPressed()) {
        hal::internal::powerButtonWoke();
    }
}
