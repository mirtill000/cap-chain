/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "feel.h"

#include <algorithm>
#include <apps/common/frame_log/frame_log.h>
#include <hal/hal.h>
#include <optional>

namespace duo::feel {

namespace {

std::optional<std::uint32_t> off_at;

}  // namespace

void pulse(float strength)
{
    const float part = std::clamp(strength, 0.0F, 1.0F);
    const auto level = [part](float full) { return static_cast<std::uint8_t>(full * part * part); };
    const frame_log::Timed timed(frame_log::Part::Light);
    GetHAL().setRgbColor(level(255.0F), level(150.0F), level(30.0F));
    off_at = GetHAL().millis() + 40U + static_cast<std::uint32_t>(160.0F * part);
}

void update(std::uint32_t now)
{
    if (off_at && static_cast<std::int32_t>(now - *off_at) >= 0) {
        stop();
    }
}

void stop()
{
    if (off_at) {
        off_at.reset();
        const frame_log::Timed timed(frame_log::Part::Light);
        GetHAL().setRgbColor(0, 0, 0);
    }
}

}  // namespace duo::feel
