/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tug_of_worlds.h"

#include "tug_game.h"

#include <assets/assets.h>

AppTugOfWorlds::AppTugOfWorlds()
    : DuoGameApp({
          .name    = "Tug of Worlds",
          .icon    = &image_app_tug_of_worlds,
          .id      = duo::GameId::TugOfWorlds,
          .caption = "Grow and eat the other one",
          .theme   = tug_of_worlds::Theme,
          .motion  = true,
      })
{
}

std::unique_ptr<duo::DuoGame> AppTugOfWorlds::createGame()
{
    return std::make_unique<tug_of_worlds::TugGame>();
}
