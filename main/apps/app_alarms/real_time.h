/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/calendar/calendar.h>
#include <cstdint>
#include <ctime>

namespace alarms {

// Between two local times, in seconds since 1970 as shown by the clock: the real seconds differ when daylight saving
// time starts or ends in between. A time that does not exist is the first one after it; of those that come twice the
// first is chosen for the end and the second for the start, because waking too early is better than too late.
inline std::int64_t realSecondsBetween(std::int64_t from, std::int64_t until)
{
    const auto local = [](std::time_t real) {
        std::tm parts = {};
        localtime_r(&real, &parts);
        // The parts, read as if there were no zone.
        const std::int64_t days = common::daysSinceEpoch(parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday);
        return days * 86400 + parts.tm_hour * 3600 + parts.tm_min * 60 + parts.tm_sec;
    };
    // No zone is further than this from UTC, and none changes twice in so little.
    constexpr std::int64_t Day = 24 * 60 * 60;
    const auto offset_at       = [&](std::int64_t real) { return local(static_cast<std::time_t>(real)) - real; };
    const auto real_of         = [&](std::int64_t shown, bool first) {
        const std::int64_t before = shown - offset_at(shown - Day);
        const std::int64_t after  = shown - offset_at(shown + Day);
        const bool before_valid   = local(static_cast<std::time_t>(before)) == shown;
        const bool after_valid    = local(static_cast<std::time_t>(after)) == shown;
        if (before_valid && after_valid) {
            return first ? before : after;
        }
        if (before_valid || after_valid) {
            return before_valid ? before : after;
        }
        // Skipped: the change comes between the two.
        std::int64_t early = after;
        std::int64_t late  = before;
        while (late - early > 1) {
            const std::int64_t middle                                        = early + (late - early) / 2;
            (local(static_cast<std::time_t>(middle)) < shown ? early : late) = middle;
        }
        return late;
    };
    return real_of(until, true) - real_of(from, false);
}

}  // namespace alarms
