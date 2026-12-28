/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>
#include <vector>

namespace settings {

struct CheckupPart {
    std::string title;
    std::vector<std::string> lines;
};

// How the device is doing, measured when the page opens. Nothing leaves the device.
std::vector<CheckupPart> checkup();
// Without it the network cannot set the clock.
bool hasTimeZone();

}  // namespace settings
