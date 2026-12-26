/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_safe_cracker.h"

#include "safe_cracker_game.h"

#include <assets/assets.h>

AppSafeCracker::AppSafeCracker()
    : MotionGameApp({
          .name      = "Safe Cracker",
          .icon      = &image_app_safe_cracker,
          .recordKey = "rec_safe",
          .hint      = "Turn, OK at the highest click",
          .theme     = safe_cracker::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppSafeCracker::createGame()
{
    return std::make_unique<safe_cracker::SafeCrackerGame>();
}
