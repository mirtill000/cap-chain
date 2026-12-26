/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_gone_fishing.h"

#include "fishing_game.h"

#include <assets/assets.h>

AppGoneFishing::AppGoneFishing()
    : MotionGameApp({
          .name            = "Gone Fishing",
          .icon            = &image_app_gone_fishing,
          .recordKey       = "rec_fishing",
          .hint            = "Flick to cast and to pull",
          .theme           = gone_fishing::Theme,
          .pauseWithArrows = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppGoneFishing::createGame()
{
    return std::make_unique<gone_fishing::FishingGame>();
}
