/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "hal_internal.h"

#include <M5IOE1.h>
#include <M5PM1.h>
#include <esp_log.h>
#include <esp_timer.h>

namespace {

constexpr char Tag[]                = "HAL-RGB";
constexpr std::uint8_t RedPin       = M5IOE1_PIN_10;
constexpr std::uint8_t GreenPin     = M5IOE1_PIN_8;
constexpr std::uint8_t BluePin      = M5IOE1_PIN_9;
constexpr std::uint8_t RedChannel   = M5IOE1_PWM_CH4;
constexpr std::uint8_t GreenChannel = M5IOE1_PWM_CH2;
constexpr std::uint8_t BlueChannel  = M5IOE1_PWM_CH1;
constexpr int Tries                 = 3;
constexpr std::int64_t CheckUs      = 2500 * 1000;

// In standby.
bool dark               = false;
bool color_done         = true;
std::int64_t checked_at = 0;

bool configureOutput(M5IOE1* device, std::uint8_t pin)
{
    m5ioe1_err_t error = M5IOE1_OK;
    device->pinModeWithRes(pin, OUTPUT, &error);
    if (error != M5IOE1_OK || device->setDriveMode(pin, M5IOE1_DRIVE_PUSHPULL) != M5IOE1_OK) {
        return false;
    }
    // What it gives without PWM.
    device->digitalWriteWithRes(pin, LOW, &error);
    return error == M5IOE1_OK;
}

std::uint8_t toDuty(std::uint8_t value)
{
    return static_cast<std::uint8_t>((static_cast<std::uint16_t>(value) * 100U + 127U) / 255U);
}

// A channel at zero still takes current: without PWM the pin stays low.
bool setDuty(M5IOE1* device, std::uint8_t channel, std::uint8_t value)
{
    return device->setPwmDuty(channel, toDuty(value), false, value > 0) == M5IOE1_OK;
}

bool setDuties(M5IOE1* device, std::uint8_t red, std::uint8_t green, std::uint8_t blue)
{
    return setDuty(device, RedChannel, red) && setDuty(device, GreenChannel, green) &&
           setDuty(device, BlueChannel, blue);
}

// The green one near the USB port. The bus can lose a message: what the chip answers is what counts.
bool setStatusLed(bool on)
{
    auto* power = hal::internal::pmic();
    for (int count = 0; power != nullptr && count < Tries; ++count) {
        std::uint8_t config = 0;
        if (power->setLedEnLevel(on) == M5PM1_OK && power->getPowerConfig(&config) == M5PM1_OK &&
            ((config & M5PM1_PWR_CFG_LED_CTRL) != 0) == on) {
            return true;
        }
    }
    return false;
}

// The color chosen by the apps, or none in standby.
bool showColor()
{
    auto* device      = hal::internal::ioe();
    const auto& color = GetHAL().getRgbColor();
    for (int count = 0; device != nullptr && count < Tries; ++count) {
        if (dark ? setDuties(device, 0, 0, 0) : setDuties(device, color.red, color.green, color.blue)) {
            return true;
        }
    }
    return false;
}

}  // namespace

namespace hal::internal {

esp_err_t rgbInit()
{
    auto* device = ioe();
    if (device == nullptr || !configureOutput(device, RedPin) || !configureOutput(device, GreenPin) ||
        !configureOutput(device, BluePin) || !setDuties(device, 0, 0, 0)) {
        ESP_LOGE(Tag, "RGB initialization failed");
        return ESP_FAIL;
    }
    ESP_LOGI(Tag, "RGB initialized and off");
    return ESP_OK;
}

void ledsSetDark(bool is_dark)
{
    dark       = is_dark;
    checked_at = esp_timer_get_time();
    color_done = showColor();
    if (!setStatusLed(!dark) || !color_done) {
        ESP_LOGW(Tag, "the LEDs did not change");
    }
}

void ledsCheck()
{
    if (!dark || esp_timer_get_time() - checked_at < CheckUs) {
        return;
    }
    checked_at          = esp_timer_get_time();
    auto* power         = pmic();
    std::uint8_t config = 0;
    if (power == nullptr || power->getPowerConfig(&config) != M5PM1_OK || (config & M5PM1_PWR_CFG_LED_CTRL) != 0) {
        ESP_LOGW(Tag, "the status LED was on in standby");
        setStatusLed(false);
    }
    if (!color_done) {
        color_done = showColor();
    }
}

}  // namespace hal::internal

bool Hal::setRgbColor(std::uint8_t red, std::uint8_t green, std::uint8_t blue)
{
    // In standby it is only remembered, and shown with the display.
    auto* device = dark ? nullptr : hal::internal::ioe();
    if (!dark && (device == nullptr || !setDuties(device, red, green, blue))) {
        return false;
    }
    _rgb_color = {.red = red, .green = green, .blue = blue};
    return true;
}
