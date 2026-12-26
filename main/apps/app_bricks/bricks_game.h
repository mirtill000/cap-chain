/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game.h>
#include <array>

namespace bricks {

inline constexpr game::Theme Theme = {
    .background = 0xFAD9DE,
    .surface    = 0xFFF7F8,
    .text       = 0x8A3B50,
    .secondary  = 0xB87384,
    .accent     = 0xE58FA3,
};

inline constexpr int Columns = 7;
inline constexpr int Rows    = 5;

// PREV and NEXT move the paddle while held, OK launches the ball. The score counts the bricks.
class BricksGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool over() const override
    {
        return _balls <= 0;
    }
    int score() const override
    {
        return _score;
    }
    std::string status() const override;

protected:
    // -1 to the left, 1 to the right.
    virtual int direction() const;

    float _paddle  = 0.0F;
    float _ball_x  = 0.0F;
    float _ball_y  = 0.0F;
    float _speed_x = 0.0F;
    float _speed_y = 0.0F;
    bool _flying   = false;
    int _level     = 1;
    std::array<std::array<bool, Columns>, Rows> _bricks{};

private:
    void buildLevel();
    void placeBall();
    float pace() const;
    void movePaddle();
    void hitBricks(bool vertical);
    void hitPaddle();

    float _paddle_speed = 0.0F;
    int _left           = 0;
    int _balls          = 0;
    int _score          = 0;
};

}  // namespace bricks
