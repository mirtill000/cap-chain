/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_duel.h"

#include "duel_game.h"

#include <assets/assets.h>

AppDuel::AppDuel()
    : DuoGameApp({
          .name    = "Duel",
          .icon    = &image_app_duel,
          .id      = duo::GameId::Duel,
          .caption = "Who is faster?",
          .theme   = duel::Theme,
          .motion  = false,
      })
{
}

std::unique_ptr<duo::DuoGame> AppDuel::createGame()
{
    return std::make_unique<duel::DuelGame>();
}
