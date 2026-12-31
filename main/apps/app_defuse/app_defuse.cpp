/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_defuse.h"

#include "defuse_game.h"

#include <assets/assets.h>

AppDefuse::AppDefuse()
    : DuoGameApp({
          .name    = "Defuse",
          .icon    = &image_app_defuse,
          .id      = duo::GameId::Defuse,
          .caption = "Together, without looking",
          .theme   = defuse::Theme,
          .motion  = false,
      })
{
}

std::unique_ptr<duo::DuoGame> AppDefuse::createGame()
{
    return std::make_unique<defuse::DefuseGame>();
}
