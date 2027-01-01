/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "checkup.h"

#include <apps/common/frame_log/frame_log.h>
#include <apps/common/power_save/power_save.h>
#include <cstdint>
#include <cstdio>
#include <hal/hal.h>

namespace {

std::string kilobytes(std::size_t bytes)
{
    return std::to_string(bytes / 1024) + " KB";
}

std::string duration(std::uint32_t milliseconds)
{
    const std::uint32_t minutes = milliseconds / 60000;
    if (minutes < 60) {
        return std::to_string(minutes) + " min";
    }
    return std::to_string(minutes / 60) + "h " + std::to_string(minutes % 60) + "m";
}

std::string clockText()
{
    if (!GetHAL().deviceSettings().autoTimeSync) {
        return "Time sync is off";
    }
    if (!settings::hasTimeZone()) {
        return "Choose the time zone";
    }
    const auto age = GetHAL().timeSyncAge();
    return age ? "Synced " + duration(*age) + " ago" : "At the next Wi-Fi";
}

std::string batteryText()
{
    char volts[16] = {};
    std::snprintf(volts, sizeof(volts), "%.2f V", GetHAL().getBatteryVoltage() / 1000.0);
    return std::to_string(GetHAL().getBatteryLevel()) + "%, " + volts;
}

}  // namespace

namespace settings {

bool hasTimeZone()
{
    return GetHAL().deviceSettings().timezone != "UTC0";
}

std::vector<CheckupPart> checkup()
{
    const DeviceCheckup device = GetHAL().checkup();
    std::vector<CheckupPart> parts;

    parts.push_back({"Last start", {device.restart, "On for " + duration(GetHAL().millis())}});
    parts.push_back({"Last crash", {device.lastCrash.empty() ? "Never" : device.lastCrash}});

    CheckupPart games = {"Frames per second", {}};
    for (const auto& game : frame_log::games()) {
        games.lines.emplace_back(game.name + ": " + std::to_string(game.framesPerSecond),
                                 "Draw " + std::to_string(game.drawingMs) + ", send " + std::to_string(game.displayMs) +
                                     " of " + std::to_string(game.wholeMs));
        games.lines.emplace_back(
            "Slowest " + std::to_string(game.slowestMs) + " ms",
            std::string("Mostly ") + frame_log::nameOf(game.blame) + ", " + std::to_string(game.blameMs) + " ms");
    }
    if (games.lines.empty()) {
        games.lines.emplace_back("Play a game first");
    }
    parts.push_back(std::move(games));

    parts.push_back({"Memory",
                     {"Free " + kilobytes(device.memoryFree), "Lowest " + kilobytes(device.memoryMinimum),
                      "Largest " + kilobytes(device.memoryLargest), "PSRAM " + kilobytes(device.externalFree)}});

    CheckupPart storage = {"Storage", {}};
    if (device.settingsUsed >= 0) {
        storage.lines.push_back("Settings " + std::to_string(device.settingsUsed) + "% full");
    }
    if (const std::size_t whole = GetHAL().fileSystemCapacity(); whole > 0) {
        const std::size_t used = whole - GetHAL().fileSystemFreeSpace();
        storage.lines.push_back("Files " + std::to_string(static_cast<std::uint64_t>(used) * 100 / whole) + "% full");
    }
    if (storage.lines.empty()) {
        storage.lines.emplace_back("Unknown");
    }
    parts.push_back(std::move(storage));

    const std::string standby = power_save::lastStandby();
    parts.push_back({"Battery", {batteryText()}});
    parts.push_back({"Last standby", {standby.empty() ? "Nothing yet" : standby}});
    parts.push_back({"Clock", {clockText()}});
    return parts;
}

}  // namespace settings
