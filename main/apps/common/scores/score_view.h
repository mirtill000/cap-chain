/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "scores.h"

#include <M5GFX.h>
#include <apps/common/motion_game/motion_game.h>
#include <assets/gfx_image.h>
#include <cstdint>
#include <string>

// Drawings shared by Trophies, Daily Challenge and Flight School.
namespace scores {

// Color of the disc.
std::uint32_t colorOf(Medal medal);
// About 2.6 radiuses tall with its ribbon, with the disc at x, y.
void drawMedal(lgfx::LGFX_Sprite& canvas, int x, int y, int radius, Medal medal);
// Null when the app is not installed.
const gfx_image_dsc_t* iconOf(const std::string& app);

struct GoalCard {
    std::string header;
    std::string app;
    std::string title;
    std::string goal;
    // Under the goal.
    std::string note;
    std::string button;
    bool done = false;
};

void drawGoal(lgfx::LGFX_Sprite& canvas, const motion_game::Theme& theme, const GoalCard& card);

}  // namespace scores
