/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_deep_dive.h"

#include "dive_game.h"

#include <assets/assets.h>

AppDeepDive::AppDeepDive()
    : MotionGameApp({
          .name      = "Deep Dive",
          .icon      = &image_app_deep_dive,
          .recordKey = "rec_dive",
          .hint      = "Tilt, OK for the sonar",
          .theme     = deep_dive::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppDeepDive::createGame()
{
    return std::make_unique<deep_dive::DiveGame>();
}
