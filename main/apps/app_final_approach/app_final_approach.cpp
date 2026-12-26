/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_final_approach.h"

#include "approach_game.h"

#include <assets/assets.h>

AppFinalApproach::AppFinalApproach()
    : MotionGameApp({
          .name        = "Final Approach",
          .icon        = &image_app_final_approach,
          .recordKey   = "rec_approach",
          .hint        = "Tilt to steer, OK for flaps",
          .theme       = final_approach::Theme,
          .pitchOption = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppFinalApproach::createGame()
{
    return std::make_unique<final_approach::ApproachGame>();
}
