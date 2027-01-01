/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace settings {

struct CheckupLine {
    CheckupLine(std::string text, std::string value = {}) : text(std::move(text)), value(std::move(value))
    {
    }
    std::string text;
    // Smaller, below it.
    std::string value;
};

struct CheckupPart {
    std::string title;
    std::vector<CheckupLine> lines;
};

// How the device is doing, measured when the page opens. Nothing leaves the device.
std::vector<CheckupPart> checkup();
// Without it the network cannot set the clock.
bool hasTimeZone();

}  // namespace settings
