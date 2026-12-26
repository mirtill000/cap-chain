/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game_app.h>
#include <memory>

class AppSequence : public game::GameApp {
public:
    AppSequence();

protected:
    std::unique_ptr<game::Game> createGame() override;
};
