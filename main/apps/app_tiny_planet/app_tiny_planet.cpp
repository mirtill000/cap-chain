/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tiny_planet.h"

#include "planet_game.h"

#include <assets/assets.h>

AppTinyPlanet::AppTinyPlanet()
    : MotionGameApp({
          .name      = "Tiny Planet",
          .icon      = &image_app_tiny_planet,
          .recordKey = "rec_planet",
          .hint      = "Eat the small, avoid the big",
          .theme     = tiny_planet::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppTinyPlanet::createGame()
{
    return std::make_unique<tiny_planet::PlanetGame>();
}
