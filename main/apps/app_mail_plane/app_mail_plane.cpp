/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_mail_plane.h"

#include "mail_game.h"

#include <assets/assets.h>

AppMailPlane::AppMailPlane()
    : MotionGameApp({
          .name      = "Mail Plane",
          .icon      = &image_app_mail_plane,
          .recordKey = "rec_mail",
          .hint      = "Tilt to turn, OK to drop",
          .theme     = mail_plane::Theme,
      })
{
}

std::unique_ptr<motion_game::MotionGame> AppMailPlane::createGame()
{
    return std::make_unique<mail_plane::MailGame>();
}
