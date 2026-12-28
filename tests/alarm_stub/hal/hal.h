/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <map>
#include <string>

// What the alarms need of main/hal/hal.h, with a clock moved by the test.
struct DateTime {
    std::uint16_t year   = 2026;
    std::uint8_t month   = 12;
    std::uint8_t day     = 28;
    std::uint8_t hour    = 0;
    std::uint8_t minute  = 0;
    std::uint8_t second  = 0;
    std::uint8_t weekday = 1;
};

class Hal {
public:
    struct Settings {
        bool use24HourClock = true;
    };

    std::string loadAppText(const char* key)
    {
        return texts[key];
    }
    bool saveAppText(const char* key, const std::string& text)
    {
        texts[key] = text;
        return true;
    }
    const Settings& deviceSettings() const
    {
        return _settings;
    }
    bool setWakeTimer(std::uint32_t left)
    {
        wakeIn = left;
        return true;
    }
    bool getDateTime(DateTime& time) const
    {
        time        = {};
        time.hour   = static_cast<std::uint8_t>(seconds / 3600);
        time.minute = static_cast<std::uint8_t>(seconds / 60 % 60);
        time.second = static_cast<std::uint8_t>(seconds % 60);
        return true;
    }

    std::uint32_t clockChanges() const
    {
        return changes;
    }

    std::map<std::string, std::string> texts;
    std::uint32_t seconds = 0;
    std::uint32_t changes = 0;
    std::uint32_t wakeIn  = 0;

private:
    Settings _settings;
};

inline Hal& GetHAL()
{
    static Hal hal;
    return hal;
}
