/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "hole_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace black_hole {

inline constexpr motion_game::Theme Theme = {
    .background = 0xDDD5EE,
    .surface    = 0xFBF9FE,
    .text       = 0x3B2F63,
    .secondary  = 0x7D719F,
    .accent     = 0x9C8AD6,
};

// The city from above, with the hole always in the middle: it is the city that gets smaller.
class HoleGame : public motion_game::MotionGame {
public:
    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        return _rules.over();
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override;

private:
    void showEvents(std::uint8_t events);
    void drawGround(lgfx::LGFX_Sprite& canvas) const;
    void drawHole(lgfx::LGFX_Sprite& canvas) const;
    void drawThings(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    particles::Particles<24> _dust;
    // Pixels for a metre.
    float _scale = 1.0F;
    float _time  = 0.0F;
    // Since something new fits.
    float _since_grown = 0.0F;
    float _pop_pause   = 0.0F;
};

}  // namespace black_hole
