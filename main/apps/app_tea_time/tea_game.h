/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "tea_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace tea_time {

inline constexpr motion_game::Theme Theme = {
    .background = 0xF8D3D8,
    .surface    = 0xFFF7F5,
    .text       = 0x7D3A4C,
    .secondary  = 0xB57181,
    .accent     = 0xE58A9A,
};

// The garden from above: it slides under the cup.
class TeaGame : public motion_game::MotionGame {
public:
    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        return _rules.phase() == Phase::Over;
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override;

private:
    void showEvents(std::uint8_t events);
    void drawPath(lgfx::LGFX_Sprite& canvas) const;
    void drawGarden(lgfx::LGFX_Sprite& canvas) const;
    void drawGuest(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    float _time = 0.0F;
    // Middle of the screen in the garden.
    Vector _view;
    float _spill_pause = 0.0F;
    // In the places of the garden.
    particles::Particles<48> _drops;
};

}  // namespace tea_time
