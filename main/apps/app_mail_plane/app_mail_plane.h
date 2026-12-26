/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/motion_game_app.h>
#include <memory>

class AppMailPlane : public motion_game::MotionGameApp {
public:
    AppMailPlane();

protected:
    std::unique_ptr<motion_game::MotionGame> createGame() override;
};
