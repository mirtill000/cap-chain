/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sumo.h"

#include "sumo_game.h"

#include <assets/assets.h>

AppSumo::AppSumo()
    : DuoGameApp({
          .name    = "Sumo",
          .icon    = &image_app_sumo,
          .id      = duo::GameId::Sumo,
          .caption = "Push the other one out",
          .theme   = sumo::Theme,
          .motion  = true,
      })
{
}

std::unique_ptr<duo::DuoGame> AppSumo::createGame()
{
    return std::make_unique<sumo::SumoGame>();
}
