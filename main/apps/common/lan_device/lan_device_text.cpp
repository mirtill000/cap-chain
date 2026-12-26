/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "lan_device_text.h"

#include <cstdio>

namespace common {

std::string addressText(const LanDevice& device)
{
    char text[16] = {};
    std::snprintf(text, sizeof(text), "%u.%u.%u.%u", device.address[0], device.address[1], device.address[2],
                  device.address[3]);
    return text;
}

std::string kindOf(const LanDevice& device)
{
    return device.self ? "This device" : (device.router ? "Router" : device.kind);
}

std::string titleOf(const LanDevice& device)
{
    if (device.self) {
        return "Captain";
    }
    if (!device.name.empty()) {
        return device.name;
    }
    return device.router ? "Router" : "No name";
}

}  // namespace common
