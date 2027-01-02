/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/motion_game_app.h>
#include <memory>

class AppBlackHole : public motion_game::MotionGameApp {
public:
    AppBlackHole();

protected:
    std::unique_ptr<motion_game::MotionGame> createGame() override;
};
