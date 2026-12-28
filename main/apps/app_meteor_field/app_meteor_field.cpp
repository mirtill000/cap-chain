/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_meteor_field.h"

#include "meteor_game.h"

#include <assets/assets.h>

AppMeteorField::AppMeteorField()
    : MotionGameApp({
          .name      = "Meteor Field",
          .icon      = &image_app_meteor_field,
          .recordKey = "rec_meteor",
          .hint      = "Tilt to fly, hold OK to fire",
          .theme     = meteor_field::Theme,
          // OK is held to fire.
          .pauseWithArrows = true,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppMeteorField::createGame()
{
    return std::make_unique<meteor_field::MeteorGame>();
}
