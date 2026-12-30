/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sea_battle.h"

#include "sea_game.h"

#include <assets/assets.h>

AppSeaBattle::AppSeaBattle()
    : DuoGameApp({
          .name    = "Sea Battle",
          .icon    = &image_app_sea_battle,
          .id      = duo::GameId::SeaBattle,
          .caption = "Find the other fleet",
          .theme   = sea_battle::Theme,
          .motion  = false,
      })
{
}

std::unique_ptr<duo::DuoGame> AppSeaBattle::createGame()
{
    return std::make_unique<sea_battle::SeaGame>();
}
