/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>

// Invented answers of the invented devices of hal_lan.cpp, in three seconds.

namespace {

constexpr std::uint32_t DurationMs = 3000;

std::vector<std::uint16_t> checked;
std::vector<std::uint16_t> answering;
std::uint32_t started_at = 0;

}  // namespace

bool Hal::startPortCheck(const std::array<std::uint8_t, 4>& address, std::vector<std::uint16_t> ports)
{
    checked    = std::move(ports);
    started_at = millis();
    switch (address[3]) {
        case 1:
            answering = {53, 80, 443};
            break;
        case 31:
            answering = {8008, 8009};
            break;
        case 40:
            answering = {80, 443, 515, 631, 9100};
            break;
        default:
            answering.clear();
            break;
    }
    return true;
}

void Hal::stopPortCheck()
{
    checked.clear();
}

int Hal::portCheckProgress() const
{
    return static_cast<int>(std::min(GetHAL().millis() - started_at, DurationMs) * 100 / DurationMs);
}

std::vector<std::uint16_t> Hal::openPorts() const
{
    const std::size_t count = checked.size() * static_cast<std::size_t>(portCheckProgress()) / 100;
    std::vector<std::uint16_t> result;
    for (std::size_t index = 0; index < count; ++index) {
        if (std::find(answering.begin(), answering.end(), checked[index]) != answering.end()) {
            result.push_back(checked[index]);
        }
    }
    return result;
}
