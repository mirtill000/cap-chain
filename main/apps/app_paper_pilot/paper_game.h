/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "paper_rules.h"

#include <apps/common/flight/ghost_game.h>
#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace paper_pilot {

inline constexpr motion_game::Theme Theme = {
    .background = 0xFBE0C8,
    .surface    = 0xFFFAF4,
    .text       = 0x80503C,
    .secondary  = 0xB07D62,
    .accent     = 0xEBA57C,
};

// Seen from the side. The rising air is drawn, so that it can be looked for.
class PaperGame : public flight::GhostGame {
public:
    PaperGame() : GhostGame("PAPER", Theme, 0.125F)
    {
    }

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
    std::string scoreText(int score) const override
    {
        return std::to_string(score) + " m";
    }
    std::string summary() const override;

private:
    int screenX(float x) const;
    int screenY(float height) const;
    void drawHills(lgfx::LGFX_Sprite& canvas) const;
    void drawCurrents(lgfx::LGFX_Sprite& canvas) const;
    void drawGround(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    float _time = 0.0F;
    // Metres at the left and at the bottom of the screen.
    float _view_x      = 0.0F;
    float _view_y      = 0.0F;
    float _trail_pause = 0.0F;
    float _wind_pause  = 0.0F;
    // In metres.
    particles::Particles<32> _trail;
};

}  // namespace paper_pilot
