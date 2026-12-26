/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/motion_game_app.h>
#include <memory>

class AppMoonLander : public motion_game::MotionGameApp {
public:
    AppMoonLander();

protected:
    std::unique_ptr<motion_game::MotionGame> createGame() override;
};
