/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_marble_maze.h"

#include "marble_game.h"

#include <assets/assets.h>

AppMarbleMaze::AppMarbleMaze()
    : GameApp({
          .name      = "Marble Maze",
          .icon      = &image_app_marble_maze,
          .recordKey = "rec_marble",
          .hint      = "Tilt to roll",
          .ownHeader = true,
          .theme     = marble::Theme,
      })
{
}

std::unique_ptr<game::Game> AppMarbleMaze::createGame()
{
    return std::make_unique<marble::MarbleGame>();
}
