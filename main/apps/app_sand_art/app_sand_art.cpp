/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sand_art.h"

#include "sand_game.h"

#include <assets/assets.h>

AppSandArt::AppSandArt()
    : MotionGameApp({
          .name      = "Sand Art",
          .icon      = &image_app_sand_art,
          .recordKey = "",
          .hint      = "Tilt the sand, flick to erase",
          .theme     = sand_art::Theme,
          .caption   = "Just for fun",
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppSandArt::createGame()
{
    return std::make_unique<sand_art::SandGame>();
}
