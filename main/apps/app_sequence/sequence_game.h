/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game.h>
#include <cstdint>
#include <vector>

namespace sequence {

inline constexpr game::Theme Theme = {
    .background = 0xE2DBF8,
    .surface    = 0xFAF8FF,
    .text       = 0x55439A,
    .secondary  = 0x8778BE,
    .accent     = 0xA897E2,
};

inline constexpr int Pads = 3;

// Shows a sequence that grows by one light each round, to be repeated with the three buttons.
class SequenceGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool animating() const override
    {
        return _redraw;
    }
    bool over() const override
    {
        return _over;
    }
    // Rounds completed.
    int score() const override
    {
        return _score;
    }

protected:
    enum class Phase : std::uint8_t {
        Show,
        Repeat,
        Wrong,
    };

    Phase _phase = Phase::Show;
    std::vector<std::uint8_t> _lights;

private:
    void nextRound();
    void light(int pad, int steps);

    std::size_t _position = 0;
    // Light on, none when negative.
    int _lit     = -1;
    int _lit_for = 0;
    int _wait    = 0;
    int _score   = 0;
    bool _redraw = true;
    bool _over   = false;
};

}  // namespace sequence
