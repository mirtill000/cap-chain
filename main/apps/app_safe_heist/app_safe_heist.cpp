/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_safe_heist.h"

#include "heist_game.h"

#include <assets/assets.h>

AppSafeHeist::AppSafeHeist()
    : DuoGameApp({
          .name    = "Safe Heist",
          .icon    = &image_app_safe_heist,
          .id      = duo::GameId::SafeHeist,
          .caption = "Together, one feels",
          .theme   = safe_heist::Theme,
          .motion  = true,
      })
{
}

std::unique_ptr<duo::DuoGame> AppSafeHeist::createGame()
{
    return std::make_unique<safe_heist::HeistGame>();
}
