/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/duo_game/duo_game_app.h>
#include <memory>

class AppDuel : public duo::DuoGameApp {
public:
    AppDuel();

protected:
    std::unique_ptr<duo::DuoGame> createGame() override;
};
