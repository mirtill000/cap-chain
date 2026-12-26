/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "tiles_board.h"

#include <apps/common/game/game.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tiles {

inline constexpr game::Theme Theme = {
    .background = 0xF7E8C8,
    .surface    = 0xFFFBF0,
    .text       = 0x7B5A20,
    .secondary  = 0xA98B52,
    .accent     = 0xE3B95B,
};

enum class Direction : std::uint8_t {
    Left,
    Right,
    Up,
    Down,
};

// Tilting slides all the tiles; equal ones join. The device goes back level between two moves.
class TilesGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool animating() const override
    {
        return _redraw || _slide_for > 0;
    }
    bool over() const override
    {
        return _over;
    }
    int score() const override
    {
        return _score;
    }
    std::string save() const override
    {
        return saveBoard(_board, _score);
    }
    bool load(const std::string& saved) override;

protected:
    // False when nothing moves.
    bool move(Direction direction);

    Board _board{};
    int _score = 0;
    bool _over = false;

private:
    struct Slide {
        int from_x         = 0;
        int from_y         = 0;
        int to_x           = 0;
        int to_y           = 0;
        std::uint8_t power = 0;
    };

    void readTilt();
    void addTile();

    // Tiles of the last move, from the places they had before it.
    std::vector<Slide> _slides;
    int _slide_for    = 0;
    int _new_x        = -1;
    int _new_y        = -1;
    int _ticks        = 0;
    float _level_x    = 0.0F;
    float _level_y    = 0.0F;
    bool _level_known = false;
    bool _ready       = false;
    bool _redraw      = true;
};

}  // namespace tiles
