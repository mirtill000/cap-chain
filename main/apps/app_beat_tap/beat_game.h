/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "beat_rules.h"

#include <apps/common/game/game.h>
#include <cstdint>
#include <string>

namespace beat_tap {

inline constexpr game::Theme Theme = {
    .background = 0xF9CFE0,
    .surface    = 0xFFF7FB,
    .text       = 0x8A2F5C,
    .secondary  = 0xB8668C,
    .accent     = 0xE489B0,
};

// Notes fall on the three buttons, in time with the music.
class BeatGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool animating() const override
    {
        return true;
    }
    bool over() const override
    {
        return _rules.over();
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string status() const override;

private:
    Rules _rules;
    // Of each button, from 1 to 0 after a press.
    float _pressed[Lanes] = {};
    // Color of the last press.
    Mark _marks[Lanes] = {};
    const char* _word  = "";
    float _word_left   = 0.0F;
    float _pulse       = 0.0F;
};

}  // namespace beat_tap
