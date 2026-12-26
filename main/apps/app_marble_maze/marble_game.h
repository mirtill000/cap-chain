/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game.h>
#include <array>
#include <cstdint>
#include <vector>

namespace marble {

inline constexpr game::Theme Theme = {
    .background = 0xFFEFB0,
    .surface    = 0xFFFBEA,
    .text       = 0x7A5A12,
    .secondary  = 0xA98838,
    .accent     = 0xE3B34C,
};

inline constexpr int MaximumCells = 8;

// Roll the marble to the hole by tilting. Each maze adds time.
class MarbleGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override
    {
        (void)event;
        return false;
    }
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool over() const override
    {
        return _time_left <= 0;
    }
    int score() const override
    {
        return _solved;
    }
    std::string status() const override;

private:
    struct Wall {
        float left;
        float top;
        float right;
        float bottom;
    };

    void buildMaze();
    void readTilt();
    void collide(const Wall& wall);

    // Walls on the right and below each cell.
    std::array<std::array<bool, MaximumCells>, MaximumCells> _right_wall = {};
    std::array<std::array<bool, MaximumCells>, MaximumCells> _lower_wall = {};
    std::vector<Wall> _walls;
    int _cells     = 0;
    int _solved    = 0;
    int _time_left = 0;
    float _x       = 0.0F;
    float _y       = 0.0F;
    float _speed_x = 0.0F;
    float _speed_y = 0.0F;
    float _radius  = 0.0F;
    // The way the device is held at the start counts as level.
    bool _level_known       = false;
    float _level_x          = 0.0F;
    float _level_y          = 0.0F;
    float _tilt_x           = 0.0F;
    float _tilt_y           = 0.0F;
    std::uint32_t _last_hit = 0;
};

}  // namespace marble
