/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_black_hole.h"

#include "hole_game.h"

#include <assets/assets.h>

AppBlackHole::AppBlackHole()
    : MotionGameApp({
          .name      = "Black Hole",
          .icon      = &image_app_black_hole,
          .recordKey = "rec_hole",
          .hint      = "Tilt under what fits",
          .theme     = black_hole::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppBlackHole::createGame()
{
    return std::make_unique<black_hole::HoleGame>();
}
