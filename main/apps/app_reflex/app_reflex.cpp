/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_reflex.h"

#include "reflex_game.h"

#include <assets/assets.h>

AppReflex::AppReflex()
    : GameApp({
          .name          = "Reflex",
          .icon          = &image_app_reflex,
          .recordKey     = "rec_reflex",
          .hint          = "Press OK on green",
          .lowerIsBetter = true,
          .ownHeader     = true,
          .theme         = reflex::Theme,
      })
{
}

std::unique_ptr<game::Game> AppReflex::createGame()
{
    return std::make_unique<reflex::ReflexGame>();
}
