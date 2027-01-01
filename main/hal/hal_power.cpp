/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "battery_gauge.h"
#include "hal_internal.h"

#include <M5IOE1.h>
#include <M5PM1.h>
#include <algorithm>
#include <array>
#include <driver/gpio.h>
#include <esp_check.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <utility>

namespace {

constexpr char Tag[]                   = "HAL-PWR";
constexpr gpio_num_t I2cScl            = GPIO_NUM_2;
constexpr gpio_num_t I2cSda            = GPIO_NUM_3;
constexpr std::uint8_t IoeAddress      = 0x4f;
constexpr std::uint8_t ChargeStatusPin = M5IOE1_PIN_3;
constexpr std::uint8_t BoostControlPin = M5IOE1_PIN_4;
constexpr std::uint8_t IrPowerPin      = M5IOE1_PIN_2;
constexpr std::uint8_t GrovePowerPin   = M5PM1_GPIO_NUM_0;
constexpr std::uint8_t ChainPowerPin   = M5PM1_GPIO_NUM_3;
// M5IOE1 exposes one PWM frequency for the LCD backlight and RGB channels.
constexpr std::uint16_t SharedPwmRateHz = 20000;
constexpr const char* IoeLogTags[]      = {
    "M5IOE1",     "M5IOE1_I2C", "M5IOE1_GPIO", "M5IOE1_ADC", "M5IOE1_PWM",
    "M5IOE1_LED", "M5IOE1_AMP", "M5IOE1_IRQ",  "M5IOE1_SYS",
};

i2c_master_bus_handle_t i2c_bus = nullptr;
M5PM1 pmic_device;
M5IOE1 ioe_device;
bool pmic_ready = false;
bool ioe_ready  = false;
bool chips_idle = false;
// What the chip said before a deep rest.
PowerSource power_source   = PowerSource::Unknown;
std::uint16_t battery_volt = 0;
bool battery_charging      = false;
bool red_was_pressed       = false;

// The first message only wakes them. The libraries would do it alone, but they count the time in ticks, that stop while
// the processor sleeps.
template <typename Chip>
void wakeChip(Chip& chip)
{
    if (chips_idle) {
        chip.sendWakeSignal();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Beside those of the libraries, for the messages that cannot wait.
i2c_master_dev_handle_t quick_ioe  = nullptr;
i2c_master_dev_handle_t quick_pmic = nullptr;
constexpr int QuickTimeoutMs       = 5;
// Readings in a row: until then the last value stays.
constexpr int MaximumLost = 3;

i2c_master_dev_handle_t addQuick(std::uint8_t address)
{
    i2c_device_config_t config     = {};
    config.dev_addr_length         = I2C_ADDR_BIT_LEN_7;
    config.device_address          = address;
    config.scl_speed_hz            = 100000;
    i2c_master_dev_handle_t device = nullptr;
    return i2c_master_bus_add_device(i2c_bus, &config, &device) == ESP_OK ? device : nullptr;
}

bool setIoeOutput(std::uint8_t pin, bool enabled, bool verify)
{
    m5ioe1_err_t error = M5IOE1_OK;
    ioe_device.pinModeWithRes(pin, OUTPUT, &error);
    if (error != M5IOE1_OK || ioe_device.setDriveMode(pin, M5IOE1_DRIVE_PUSHPULL) != M5IOE1_OK) {
        return false;
    }
    ioe_device.digitalWriteWithRes(pin, enabled ? HIGH : LOW, &error);
    if (error != M5IOE1_OK) {
        return false;
    }
    return !verify || (ioe_device.digitalReadWithRes(pin, &error) == (enabled ? HIGH : LOW) && error == M5IOE1_OK);
}

bool setPmicOutput(std::uint8_t pin, bool enabled)
{
    m5pm1_err_t error = M5PM1_OK;
    pmic_device.pinModeWithRes(pin, OUTPUT, &error);
    if (error != M5PM1_OK) {
        return false;
    }
    pmic_device.digitalWriteWithRes(pin, enabled ? HIGH : LOW, &error);
    return error == M5PM1_OK;
}

}  // namespace

namespace hal::internal {

esp_err_t powerInit()
{
    for (const char* tag : IoeLogTags) {
        esp_log_level_set(tag, ESP_LOG_NONE);
    }

    i2c_master_bus_config_t config      = {};
    config.clk_source                   = I2C_CLK_SRC_DEFAULT;
    config.i2c_port                     = I2C_NUM_0;
    config.scl_io_num                   = I2cScl;
    config.sda_io_num                   = I2cSda;
    config.glitch_ignore_cnt            = 7;
    config.flags.enable_internal_pullup = false;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&config, &i2c_bus), Tag, "failed to initialize I2C bus");

    if (pmic_device.begin(i2c_bus, M5PM1_DEFAULT_ADDR, M5PM1_I2C_FREQ_100K) != M5PM1_OK) {
        ESP_LOGE(Tag, "M5PM1 initialization failed");
        return ESP_FAIL;
    }
    pmic_ready               = true;
    std::uint8_t wake_source = 0;
    if (pmic_device.getWakeSource(&wake_source, M5PM1_CLEAN_ONCE) == M5PM1_OK) {
        ESP_LOGI(Tag, "turned on by 0x%02x%s", static_cast<unsigned>(wake_source),
                 (wake_source & M5PM1_WAKE_SRC_TIM) != 0 ? ", the timer of an alarm" : "");
    }
    if (pmic_device.setI2cSleepTime(0) != M5PM1_OK || pmic_device.setChargeEnable(true) != M5PM1_OK ||
        pmic_device.setLedEnLevel(true) != M5PM1_OK || pmic_device.setBoostEnable(false) != M5PM1_OK ||
        pmic_device.setSingleResetDisable(true) != M5PM1_OK || pmic_device.setDoubleOffDisable(false) != M5PM1_OK) {
        ESP_LOGE(Tag, "M5PM1 startup configuration failed");
        return ESP_FAIL;
    }

    if (ioe_device.begin(i2c_bus, IoeAddress, M5IOE1_I2C_FREQ_100K, M5IOE1_INT_MODE_DISABLED) != M5IOE1_OK) {
        ESP_LOGE(Tag, "M5IOE1 initialization failed");
        return ESP_FAIL;
    }
    ioe_ready = true;
    if (ioe_device.setI2cSleepTime(0) != M5IOE1_OK || ioe_device.setPwmFrequency(SharedPwmRateHz) != M5IOE1_OK) {
        ESP_LOGE(Tag, "M5IOE1 startup configuration failed");
        return ESP_FAIL;
    }

    m5ioe1_err_t charge_error = M5IOE1_OK;
    ioe_device.pinModeWithRes(ChargeStatusPin, INPUT_PULLUP, &charge_error);
    if (charge_error != M5IOE1_OK || !setIoeOutput(BoostControlPin, false, false) ||
        !setPmicOutput(GrovePowerPin, false) || !setPmicOutput(ChainPowerPin, false) ||
        !setIoeOutput(IrPowerPin, false, true)) {
        ESP_LOGE(Tag, "power rail initialization failed");
        return ESP_FAIL;
    }

    quick_ioe  = addQuick(IoeAddress);
    quick_pmic = addQuick(M5PM1_DEFAULT_ADDR);

    ESP_LOGI(Tag, "power initialized, external rails and IR are off");
    return ESP_OK;
}

i2c_master_bus_handle_t i2cBus()
{
    return i2c_bus;
}

bool ioeSend(std::uint8_t first, const std::uint8_t* data, std::size_t size)
{
    std::array<std::uint8_t, 5> message{};
    if (quick_ioe == nullptr || size >= message.size()) {
        return false;
    }
    message[0] = first;
    std::copy_n(data, size, message.begin() + 1);
    return i2c_master_transmit(quick_ioe, message.data(), size + 1, QuickTimeoutMs) == ESP_OK;
}

bool pmicRead(std::uint8_t address, std::uint8_t* data, std::size_t size)
{
    return quick_pmic != nullptr &&
           i2c_master_transmit_receive(quick_pmic, &address, 1, data, size, QuickTimeoutMs) == ESP_OK;
}

bool pmicRead(std::uint8_t address, std::uint8_t& value)
{
    return pmicRead(address, &value, 1);
}

bool ioeRead(std::uint8_t address, std::uint8_t& value)
{
    return quick_ioe != nullptr &&
           i2c_master_transmit_receive(quick_ioe, &address, 1, &value, 1, QuickTimeoutMs) == ESP_OK;
}

bool readPowerButton(bool& down)
{
    std::uint8_t value = 0;
    if (pmic() == nullptr || !pmicRead(M5PM1_REG_BTN_STATUS, value)) {
        return false;
    }
    down = (value & 0x01U) != 0;
    red_was_pressed |= (value & 0x80U) != 0;
    return true;
}

bool takePowerButtonPress()
{
    bool down = false;
    if (!readPowerButton(down)) {
        readPowerButton(down);
    }
    return std::exchange(red_was_pressed, false);
}

M5PM1* pmic()
{
    if (!pmic_ready) {
        return nullptr;
    }
    wakeChip(pmic_device);
    return &pmic_device;
}

M5IOE1* ioe()
{
    if (!ioe_ready) {
        return nullptr;
    }
    wakeChip(ioe_device);
    return &ioe_device;
}

bool chipsSetIdle(bool idle)
{
    auto* power    = pmic();
    auto* expander = ioe();
    if (power == nullptr || expander == nullptr) {
        return false;
    }
    const std::uint8_t seconds = idle ? 1 : 0;
    const bool power_done      = power->setI2cSleepTime(seconds) == M5PM1_OK;
    const bool expander_done   = expander->setI2cSleepTime(seconds) == M5IOE1_OK;
    chips_idle                 = idle;
    return power_done && expander_done;
}

void refreshPowerSource()
{
    static int lost    = 0;
    std::uint8_t value = 0;
    if (pmic() == nullptr || (!pmicRead(M5PM1_REG_PWR_SRC, value) && !pmicRead(M5PM1_REG_PWR_SRC, value))) {
        // A moment of silence changes nothing.
        if (++lost > MaximumLost) {
            power_source = PowerSource::Unknown;
        }
        return;
    }
    lost         = 0;
    power_source = PowerSource::Unknown;
    switch (static_cast<m5pm1_pwr_src_t>(value & 0x07U)) {
        case M5PM1_PWR_SRC_BAT:
            power_source = PowerSource::Battery;
            break;
        case M5PM1_PWR_SRC_5VIN:
            power_source = PowerSource::TypeC;
            break;
        case M5PM1_PWR_SRC_5VINOUT:
            power_source = PowerSource::Chain;
            break;
        default:
            break;
    }
}

}  // namespace hal::internal

std::uint16_t Hal::getBatteryVoltage()
{
    if (hal::internal::isDeepResting()) {
        return battery_volt;
    }
    static int lost = 0;
    std::array<std::uint8_t, 2> data{};
    if (hal::internal::pmic() != nullptr && hal::internal::pmicRead(M5PM1_REG_VBAT_L, data.data(), data.size())) {
        lost         = 0;
        battery_volt = static_cast<std::uint16_t>(data[0] | data[1] << 8U);
    } else if (++lost > MaximumLost) {
        battery_volt = 0;
    }
    return battery_volt;
}

int Hal::getBatteryLevel()
{
    static hal::BatteryGauge gauge;
    return gauge.update(getBatteryVoltage(), millis());
}

PowerSource Hal::getPowerSource()
{
    if (!hal::internal::isDeepResting()) {
        hal::internal::refreshPowerSource();
    }
    return power_source;
}

std::uint16_t Hal::getInputVoltage()
{
    auto* device = hal::internal::pmic();
    if (device == nullptr) {
        return 0;
    }

    std::uint16_t millivolts = 0;
    if (getPowerSource() == PowerSource::Chain) {
        return device->read5VInOut(&millivolts) == M5PM1_OK ? millivolts : 0;
    }
    return device->readVin(&millivolts) == M5PM1_OK ? millivolts : 0;
}

bool Hal::isBatteryCharging()
{
    static int lost     = 0;
    std::uint8_t levels = 0;
    if (hal::internal::ioe() != nullptr && hal::internal::ioeRead(M5IOE1_REG_GPIO_IN_L, levels)) {
        lost             = 0;
        battery_charging = (levels >> ChargeStatusPin & 1U) == 0;
    } else if (++lost > MaximumLost) {
        battery_charging = false;
    }
    return battery_charging;
}

bool Hal::setBatteryChargingEnabled(bool enabled)
{
    auto* device = hal::internal::pmic();
    if (device == nullptr || device->setChargeEnable(enabled) != M5PM1_OK) {
        return false;
    }
    _battery_charging_enabled = enabled;
    return true;
}

bool Hal::isBatteryChargingEnabled()
{
    auto* device        = hal::internal::pmic();
    std::uint8_t config = 0;
    return device != nullptr && device->getPowerConfig(&config) == M5PM1_OK && (config & M5PM1_PWR_CFG_CHG_EN) != 0;
}

bool Hal::setPortPowerEnabled(bool enabled)
{
    auto* power = hal::internal::pmic();
    auto* ioe   = hal::internal::ioe();
    if (power == nullptr || ioe == nullptr || !setIoeOutput(BoostControlPin, enabled, false) ||
        !setPmicOutput(GrovePowerPin, enabled) || !setPmicOutput(ChainPowerPin, enabled) ||
        power->setBoostEnable(enabled) != M5PM1_OK) {
        return false;
    }
    _port_power_enabled = enabled;
    return true;
}

bool Hal::setWakeTimer(std::uint32_t seconds)
{
    auto* device = hal::internal::pmic();
    if (device == nullptr) {
        return false;
    }
    return (seconds == 0 ? device->timerClear() : device->timerSet(seconds, M5PM1_TIM_ACTION_POWERON)) == M5PM1_OK;
}

bool Hal::setPowerButtonDoubleClickEnabled(bool enabled)
{
    if (_power_button_double_click_enabled == enabled) {
        return true;
    }

    auto* device = hal::internal::pmic();
    if (device == nullptr || device->setDoubleOffDisable(!enabled) != M5PM1_OK) {
        return false;
    }
    _power_button_double_click_enabled = enabled;
    return true;
}

bool Hal::setIrPowerEnabled(bool enabled)
{
    if (hal::internal::ioe() == nullptr || !setIoeOutput(IrPowerPin, enabled, true)) {
        return false;
    }
    _ir_power_enabled = enabled;
    if (enabled) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return true;
}
