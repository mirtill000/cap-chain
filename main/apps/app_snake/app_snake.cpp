/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_snake.h"

#include "snake_game.h"

#include <assets/assets.h>

AppSnake::AppSnake()
    : GameApp({
          .name      = "Snake",
          .icon      = &image_app_snake,
          .recordKey = "rec_snake",
          .hint      = "PREV and NEXT turn",
          .theme     = snake::Theme,
      })
{
}

std::unique_ptr<game::Game> AppSnake::createGame()
{
    return std::make_unique<snake::SnakeGame>();
}
