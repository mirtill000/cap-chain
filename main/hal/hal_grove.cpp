/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mutex>

namespace {

constexpr char Tag[] = "HAL-GROVE";
// Yellow and white wires of the port. SDA is on the yellow one in the units of M5Stack.
constexpr gpio_num_t YellowPin       = GPIO_NUM_6;
constexpr gpio_num_t WhitePin        = GPIO_NUM_7;
constexpr std::uint8_t FirstAddress  = 0x08;
constexpr std::uint8_t LastAddress   = 0x77;
constexpr int ProbeTimeoutMs         = 25;
constexpr std::uint32_t PowerUpMs    = 250;
constexpr std::uint32_t LineSettleUs = 200;

std::mutex bus_mutex;
bool active      = false;
bool powered     = false;
bool powered_now = false;

void release()
{
    for (const gpio_num_t pin : {YellowPin, WhitePin}) {
        gpio_reset_pin(pin);
        // Without the pull-up, that would feed a unit that is off.
        gpio_set_pull_mode(pin, GPIO_FLOATING);
    }
}

bool linesAreHigh()
{
    for (const gpio_num_t pin : {YellowPin, WhitePin}) {
        gpio_reset_pin(pin);
        gpio_set_direction(pin, GPIO_MODE_INPUT);
        gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
    }
    esp_rom_delay_us(LineSettleUs);
    return gpio_get_level(YellowPin) == 1 && gpio_get_level(WhitePin) == 1;
}

GroveState probe(gpio_num_t sda, gpio_num_t scl, std::vector<std::uint8_t>& addresses)
{
    i2c_master_bus_config_t config      = {};
    config.clk_source                   = I2C_CLK_SRC_DEFAULT;
    config.i2c_port                     = -1;
    config.sda_io_num                   = sda;
    config.scl_io_num                   = scl;
    config.glitch_ignore_cnt            = 7;
    config.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus         = nullptr;
    if (i2c_new_master_bus(&config, &bus) != ESP_OK) {
        ESP_LOGE(Tag, "failed to open the bus");
        return GroveState::Failed;
    }
    GroveState state = GroveState::Ready;
    for (std::uint8_t address = FirstAddress; address <= LastAddress; ++address) {
        const esp_err_t result = i2c_master_probe(bus, address, ProbeTimeoutMs);
        if (result == ESP_OK) {
            addresses.push_back(address);
        } else if (result != ESP_ERR_NOT_FOUND) {
            // The bus does not work: the other addresses would only take more time.
            state = GroveState::LineLow;
            break;
        }
    }
    i2c_del_master_bus(bus);
    return state;
}

}  // namespace

bool Hal::beginGroveI2c()
{
    std::lock_guard<std::mutex> lock(bus_mutex);
    if (active) {
        return true;
    }
    // Turning the output on against an external supply would join the two.
    powered = getPowerSource() != PowerSource::Chain;
    if (powered && !setPortPowerEnabled(true)) {
        ESP_LOGE(Tag, "failed to power the port");
        setPortPowerEnabled(false);
        return false;
    }
    active      = true;
    powered_now = true;
    return true;
}

void Hal::endGroveI2c()
{
    std::lock_guard<std::mutex> lock(bus_mutex);
    if (!active) {
        return;
    }
    active = false;
    release();
    if (powered) {
        setPortPowerEnabled(false);
    }
}

GroveScan Hal::scanGroveI2c()
{
    std::lock_guard<std::mutex> lock(bus_mutex);
    GroveScan scan;
    if (!active) {
        scan.state = GroveState::Failed;
        return scan;
    }
    if (powered_now) {
        vTaskDelay(pdMS_TO_TICKS(PowerUpMs));
        powered_now = false;
    }
    if (!linesAreHigh()) {
        scan.state = GroveState::LineLow;
        return scan;
    }
    scan.state = probe(YellowPin, WhitePin, scan.addresses);
    if (scan.state == GroveState::Ready && scan.addresses.empty()) {
        scan.state   = probe(WhitePin, YellowPin, scan.addresses);
        scan.swapped = !scan.addresses.empty();
    }
    return scan;
}
