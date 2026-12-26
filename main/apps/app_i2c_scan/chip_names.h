/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>

namespace i2c_scan {

struct Chip {
    std::uint8_t address = 0;
    const char* name     = "";
};

// Parts often found at an address. Others use the same ones: an address alone does not tell which.
inline constexpr std::array<Chip, 27> Chips = {{
    {0x10, "VEML7700"},      {0x20, "PCF8574"},       {0x23, "BH1750"},         {0x27, "LCD, PCF8574"},
    {0x28, "RFID, BNO055"},  {0x29, "VL53L0X"},       {0x38, "AHT20"},          {0x39, "APDS-9960"},
    {0x3C, "OLED, SSD1306"}, {0x3D, "OLED, SSD1306"}, {0x40, "INA219, HTU21"},  {0x44, "SHT3x, SHT4x"},
    {0x45, "SHT3x, SHT4x"},  {0x48, "ADS1115"},       {0x50, "EEPROM"},         {0x51, "PCF8563"},
    {0x53, "ADXL345"},       {0x57, "MAX30102"},      {0x58, "SGP30"},          {0x59, "SGP40"},
    {0x5A, "MLX90614"},      {0x61, "SCD30"},         {0x62, "SCD40"},          {0x68, "DS3231, MPU6050"},
    {0x69, "MPU6050"},       {0x76, "BME280"},        {0x77, "BME280, BMP280"},
}};

}  // namespace i2c_scan
