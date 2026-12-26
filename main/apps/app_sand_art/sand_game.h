/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "sand_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <array>
#include <cstdint>

namespace sand_art {

inline constexpr motion_game::Theme Theme = {
    .background = 0xF9E3BE,
    .surface    = 0xFFFBF2,
    .text       = 0x7A5230,
    .secondary  = 0xAE8656,
    .accent     = 0xE3A650,
};

// It has neither an end nor points. OK pours and stops, PREV and NEXT change the color, a flick throws the sand away.
class SandGame : public motion_game::MotionGame {
public:
    SandGame();

    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        return false;
    }
    int score() const override
    {
        return 0;
    }
    bool resting() const override
    {
        return _rules.still() && _palette <= 0.0F;
    }

private:
    void drawPalette(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    // Colors of the cells, as the display wants them.
    std::array<std::uint16_t, 1 + ColorCount * ShadeCount> _colors{};
    // Seconds left to show the colors.
    float _palette     = 0.0F;
    float _sound_pause = 0.0F;
};

}  // namespace sand_art
