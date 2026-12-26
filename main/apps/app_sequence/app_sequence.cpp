/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_sequence.h"

#include "sequence_game.h"

#include <assets/assets.h>

AppSequence::AppSequence()
    : GameApp({
          .name      = "Sequence",
          .icon      = &image_app_sequence,
          .recordKey = "rec_sequence",
          .hint      = "Repeat the lights",
          .theme     = sequence::Theme,
      })
{
}

std::unique_ptr<game::Game> AppSequence::createGame()
{
    return std::make_unique<sequence::SequenceGame>();
}
