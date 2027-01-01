/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/motion_game_app.h>
#include <memory>

class AppDeepDive : public motion_game::MotionGameApp {
public:
    AppDeepDive();

protected:
    std::unique_ptr<motion_game::MotionGame> createGame() override;
};
