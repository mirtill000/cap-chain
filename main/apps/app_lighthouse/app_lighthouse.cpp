/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lighthouse.h"

#include "lighthouse_game.h"

#include <assets/assets.h>

AppLighthouse::AppLighthouse()
    : MotionGameApp({
          .name      = "Lighthouse",
          .icon      = &image_app_lighthouse,
          .recordKey = "rec_light",
          .hint      = "Turn the light, OK widens it",
          .theme     = lighthouse::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppLighthouse::createGame()
{
    return std::make_unique<lighthouse::LighthouseGame>();
}
