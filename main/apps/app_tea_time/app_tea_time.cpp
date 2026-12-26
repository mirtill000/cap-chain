/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tea_time.h"

#include "tea_game.h"

#include <assets/assets.h>

AppTeaTime::AppTeaTime()
    : MotionGameApp({
          .name      = "Tea Time",
          .icon      = &image_app_tea_time,
          .recordKey = "rec_tea",
          .hint      = "Tilt slowly, do not spill",
          .theme     = tea_time::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppTeaTime::createGame()
{
    return std::make_unique<tea_time::TeaGame>();
}
