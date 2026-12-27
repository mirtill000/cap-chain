/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ski_slalom.h"

#include "slalom_game.h"

#include <assets/assets.h>

AppSkiSlalom::AppSkiSlalom()
    : MotionGameApp({
          .name      = "Ski Slalom",
          .icon      = &image_app_ski_slalom,
          .recordKey = "rec_ski",
          .hint      = "Tilt to pass the gates",
          .theme     = ski_slalom::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppSkiSlalom::createGame()
{
    return std::make_unique<ski_slalom::SlalomGame>();
}
