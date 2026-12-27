/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "night.h"

#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>

namespace {

constexpr char SavedKey[]         = "night_mode";
constexpr std::uint32_t RefreshMs = 5000;

constexpr night::Palette Day  = {0xCBDEEE, 0x899BB9, 0x6C7FA2, 0x7C8FAE, 0x9CAFC8,
                                 0xF4F4F5, 0x4A5A78, 0x7C8FAE, 0x63717D};
constexpr night::Palette Dark = {0x1D2536, 0x5B6F98, 0x3A4968, 0x9AABC9, 0x465473,
                                 0x2D3850, 0xDCE4F2, 0x93A3C2, 0xA9B6CE};

std::optional<night::Mode> chosen;
bool dark                = false;
bool known               = false;
std::uint32_t checked_at = 0;

void check()
{
    DateTime time;
    const bool now_dark = night::isNight(night::mode(), GetHAL().getDateTime(time) ? time.hour : -1);
    if (now_dark != dark) {
        mclog::tagInfo("Night", "{}", now_dark ? "on" : "off");
    }
    dark  = now_dark;
    known = true;
}

}  // namespace

namespace night {

Mode mode()
{
    if (!chosen) {
        chosen = parseMode(GetHAL().loadAppText(SavedKey));
    }
    return *chosen;
}

bool setMode(Mode mode)
{
    if (!GetHAL().saveAppText(SavedKey, serializeMode(mode))) {
        return false;
    }
    chosen = mode;
    check();
    return true;
}

void update(std::uint32_t now)
{
    if (!known || now - checked_at >= RefreshMs) {
        checked_at = now;
        check();
    }
}

bool active()
{
    if (!known) {
        check();
    }
    return dark;
}

const Palette& palette()
{
    return active() ? Dark : Day;
}

int light(int usual)
{
    return active() ? nightLight(usual) : usual;
}

}  // namespace night
