/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/motion_game_app.h>
#include <memory>

class AppSkiSlalom : public motion_game::MotionGameApp {
public:
    AppSkiSlalom();

protected:
    std::unique_ptr<motion_game::MotionGame> createGame() override;
};
