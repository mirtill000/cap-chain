/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ring_pong.h"

#include "ring_game.h"

#include <assets/assets.h>

AppRingPong::AppRingPong()
    : DuoGameApp({
          .name    = "Ring Pong",
          .icon    = &image_app_ring_pong,
          .id      = duo::GameId::RingPong,
          .caption = "First to five points",
          .theme   = ring_pong::Theme,
          .motion  = true,
      })
{
}

std::unique_ptr<duo::DuoGame> AppRingPong::createGame()
{
    return std::make_unique<ring_pong::RingGame>();
}
