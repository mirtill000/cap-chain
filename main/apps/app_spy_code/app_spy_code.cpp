/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_spy_code.h"

#include "spy_game.h"

#include <assets/assets.h>

AppSpyCode::AppSpyCode()
    : DuoGameApp({
          .name    = "Spy Code",
          .icon    = &image_app_spy_code,
          .id      = duo::GameId::SpyCode,
          .caption = "Hide a code, open theirs",
          .theme   = spy_code::Theme,
      })
{
}

std::unique_ptr<duo::DuoGame> AppSpyCode::createGame()
{
    return std::make_unique<spy_code::SpyGame>();
}
