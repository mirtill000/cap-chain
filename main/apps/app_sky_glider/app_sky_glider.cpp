/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sky_glider.h"

#include "glider_game.h"

#include <assets/assets.h>

AppSkyGlider::AppSkyGlider()
    : MotionGameApp({
          .name        = "Sky Glider",
          .icon        = &image_app_sky_glider,
          .recordKey   = "rec_glider",
          .hint        = "Fly through the rings",
          .theme       = sky_glider::Theme,
          .pitchOption = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppSkyGlider::createGame()
{
    return std::make_unique<sky_glider::GliderGame>();
}
