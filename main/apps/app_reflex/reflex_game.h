/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game.h>
#include <array>
#include <cstdint>

namespace reflex {

inline constexpr game::Theme Theme = {
    .background = 0xFFD9CF,
    .surface    = 0xFFF8F5,
    .text       = 0x94402F,
    .secondary  = 0xBC7566,
    .accent     = 0xF0937F,
};

inline constexpr int Rounds = 5;

// Press OK as soon as the screen changes. The score is the average of all rounds.
class ReflexGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    void presented() override;
    bool animating() const override
    {
        return _redraw;
    }
    bool over() const override
    {
        return _over;
    }
    int score() const override;
    std::string scoreText(int score) const override
    {
        return std::to_string(score) + " ms";
    }

private:
    enum class Phase : std::uint8_t {
        Wait,
        Go,
        Result,
        TooSoon,
    };

    void enter(Phase phase, int steps);

    Phase _phase                   = Phase::Wait;
    std::array<int, Rounds> _times = {};
    int _round                     = 0;
    int _steps_left                = 0;
    std::uint32_t _shown_at        = 0;
    bool _timing                   = false;
    bool _redraw                   = true;
    bool _over                     = false;
};

}  // namespace reflex
