/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ble_text.h"

#include <cstdio>

namespace common {

std::string bleProblem(BleStart result)
{
    switch (result) {
        case BleStart::RadioBusy:
            return "Wi-Fi is busy";
        case BleStart::NoMemory:
            return "Not enough memory";
        case BleStart::Failed:
            return "Bluetooth failed";
        default:
            return {};
    }
}

std::string bleAddress(const BleDevice& device)
{
    char text[18] = {};
    const auto& a = device.address;
    std::snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", a[0], a[1], a[2], a[3], a[4], a[5]);
    return text;
}

std::string bleName(const BleDevice& device)
{
    if (!device.name.empty()) {
        return device.name;
    }
    const std::string address = bleAddress(device);
    return "No name " + address.substr(address.size() - 5);
}

}  // namespace common
