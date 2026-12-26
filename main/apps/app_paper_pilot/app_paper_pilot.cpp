/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_paper_pilot.h"

#include "paper_game.h"

#include <assets/assets.h>

AppPaperPilot::AppPaperPilot()
    : MotionGameApp({
          .name        = "Paper Pilot",
          .icon        = &image_app_paper_pilot,
          .recordKey   = "rec_paper",
          .hint        = "Flick to throw, tilt to glide",
          .theme       = paper_pilot::Theme,
          .pitchOption = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppPaperPilot::createGame()
{
    return std::make_unique<paper_pilot::PaperGame>();
}
