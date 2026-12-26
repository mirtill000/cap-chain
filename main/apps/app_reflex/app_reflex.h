/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game_app.h>
#include <memory>

class AppReflex : public game::GameApp {
public:
    AppReflex();

protected:
    std::unique_ptr<game::Game> createGame() override;
};
