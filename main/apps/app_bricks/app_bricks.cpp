/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_bricks.h"

#include "bricks_game.h"

#include <assets/assets.h>

AppBricks::AppBricks()
    : GameApp({
          .name      = "Bricks",
          .icon      = &image_app_bricks,
          .recordKey = "rec_bricks",
          .hint      = "PREV and NEXT move",
          .theme     = bricks::Theme,
      })
{
}

std::unique_ptr<game::Game> AppBricks::createGame()
{
    return std::make_unique<bricks::BricksGame>();
}
