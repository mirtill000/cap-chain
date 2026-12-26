/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game_app.h>
#include <memory>

class AppTiles : public game::GameApp {
public:
    AppTiles();

protected:
    std::unique_ptr<game::Game> createGame() override;
};
