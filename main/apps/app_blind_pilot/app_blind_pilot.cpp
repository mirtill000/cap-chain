/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_blind_pilot.h"

#include "pilot_game.h"

#include <assets/assets.h>

AppBlindPilot::AppBlindPilot()
    : DuoGameApp({
          .name    = "Blind Pilot",
          .icon    = &image_app_blind_pilot,
          .id      = duo::GameId::BlindPilot,
          .caption = "One steers, one sees",
          .theme   = blind_pilot::Theme,
          .motion  = true,
      })
{
}

std::unique_ptr<duo::DuoGame> AppBlindPilot::createGame()
{
    return std::make_unique<blind_pilot::PilotGame>();
}
