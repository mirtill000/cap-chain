/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/calendar/calendar.h>
#include <cstdint>
#include <hal/hal.h>

namespace pet {

// Seconds of local time, or the fallback without a clock.
inline std::int64_t secondsNow(std::int64_t fallback)
{
    DateTime now;
    if (!GetHAL().getDateTime(now)) {
        return fallback;
    }
    return static_cast<std::int64_t>(common::daysSinceEpoch(now.year, now.month, now.day)) * 86400 + now.hour * 3600 +
           now.minute * 60 + now.second;
}

}  // namespace pet
