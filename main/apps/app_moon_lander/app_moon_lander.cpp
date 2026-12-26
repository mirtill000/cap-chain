/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_moon_lander.h"

#include "lander_game.h"

#include <assets/assets.h>

AppMoonLander::AppMoonLander()
    : MotionGameApp({
          .name            = "Moon Lander",
          .icon            = &image_app_moon_lander,
          .recordKey       = "rec_lander",
          .hint            = "Tilt to turn, hold OK to fly",
          .theme           = moon_lander::Theme,
          .pauseWithArrows = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppMoonLander::createGame()
{
    return std::make_unique<moon_lander::LanderGame>();
}
