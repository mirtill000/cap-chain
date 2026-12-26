/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_gyro_pong.h"

#include "pong_game.h"

#include <assets/assets.h>

AppGyroPong::AppGyroPong()
    : MotionGameApp({
          .name      = "Gyro Pong",
          .icon      = &image_app_gyro_pong,
          .recordKey = "rec_pong",
          .hint      = "Turn to keep the ball in",
          .theme     = gyro_pong::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppGyroPong::createGame()
{
    return std::make_unique<gyro_pong::PongGame>();
}
