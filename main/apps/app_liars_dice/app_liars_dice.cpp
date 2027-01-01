/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_liars_dice.h"

#include "liars_game.h"

#include <assets/assets.h>

AppLiarsDice::AppLiarsDice()
    : DuoGameApp({
          .name    = "Liar's Dice",
          .icon    = &image_app_liars_dice,
          .id      = duo::GameId::LiarsDice,
          .caption = "Say more, or call the lie",
          .theme   = liars_dice::Theme,
      })
{
}

std::unique_ptr<duo::DuoGame> AppLiarsDice::createGame()
{
    return std::make_unique<liars_dice::LiarsGame>();
}
