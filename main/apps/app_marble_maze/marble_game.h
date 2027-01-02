/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "marble_rules.h"

#include <apps/common/game/game.h>

#include <cstdint>
#include <string>

namespace marble {

inline constexpr game::Theme Theme = {
    .background = 0xFFEFB0,
    .surface    = 0xFFFBEA,
    .text       = 0x7A5A12,
    .secondary  = 0xA98838,
    .accent     = 0xE3B34C,
};

// Roll the marble to the hole by tilting. Each maze adds time.
class MarbleGame : public game::Game {
public:
    MarbleGame();

    void start() override;
    bool input(input::KeyEvent) override
    {
        return false;
    }
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool over() const override
    {
        return _rules.over();
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string status() const override;
    std::string choice() const override
    {
        return _level == Level::Hard ? "Hard, points x2" : "Normal";
    }
    void choose(int direction) override;

private:
    void readTilt();
    void drawWalls(lgfx::LGFX_Sprite& canvas, float seen) const;

    Rules _rules;
    Level _level = Level::Normal;
    // The way the device is held at the start counts as level.
    bool _level_known       = false;
    float _level_x          = 0.0F;
    float _level_y          = 0.0F;
    float _tilt_x           = 0.0F;
    float _tilt_y           = 0.0F;
    std::uint32_t _last_hit = 0;
};

}  // namespace marble
