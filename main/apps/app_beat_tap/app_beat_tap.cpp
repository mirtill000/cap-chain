/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_beat_tap.h"

#include "beat_game.h"

#include <assets/assets.h>

AppBeatTap::AppBeatTap()
    : GameApp({
          .name      = "Beat Tap",
          .icon      = &image_app_beat_tap,
          .recordKey = "rec_beat",
          .hint      = "Press on the beat",
          .theme     = beat_tap::Theme,
      })
{
}

std::unique_ptr<game::Game> AppBeatTap::createGame()
{
    return std::make_unique<beat_tap::BeatGame>();
}
