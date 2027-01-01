/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/duo_game/duo_game_app.h>
#include <memory>

class AppTugOfWorlds : public duo::DuoGameApp {
public:
    AppTugOfWorlds();

protected:
    std::unique_ptr<duo::DuoGame> createGame() override;
};
