/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tiles.h"

#include "tiles_game.h"

#include <assets/assets.h>

AppTiles::AppTiles()
    : GameApp({
          .name      = "2048",
          .icon      = &image_app_tiles,
          .recordKey = "rec_tiles",
          .savedKey  = "tiles_game",
          .hint      = "Tilt to slide",
          .theme     = tiles::Theme,
      })
{
}

std::unique_ptr<game::Game> AppTiles::createGame()
{
    return std::make_unique<tiles::TilesGame>();
}
