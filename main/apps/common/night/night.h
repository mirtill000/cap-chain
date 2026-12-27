/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "night_rules.h"

#include <cstdint>

// Dark colors for the dashboard, the menus and Settings, and a lower light everywhere.
namespace night {

struct Palette {
    std::uint32_t background;
    std::uint32_t selector;
    std::uint32_t panel;
    std::uint32_t indicator;
    std::uint32_t indicatorDim;
    std::uint32_t tile;
    std::uint32_t text;
    std::uint32_t secondary;
    std::uint32_t status;
};

// The background of the icons, which becomes the one of the tiles.
inline constexpr std::uint32_t IconBackground = 0xF4F4F5;

Mode mode();
bool setMode(Mode mode);

// Called by the main loop.
void update(std::uint32_t now);
bool active();
const Palette& palette();
// The light chosen in Settings, or a lower one.
int light(int usual);

}  // namespace night
