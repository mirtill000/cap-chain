/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "glider_rules.h"

#include <apps/common/flight/camera.h>
#include <apps/common/flight/ghost_game.h>
#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace sky_glider {

inline constexpr motion_game::Theme Theme = {
    .background = 0xD3E9E4,
    .surface    = 0xF8FDFB,
    .text       = 0x2F5F5A,
    .secondary  = 0x67958F,
    .accent     = 0x6DBBAA,
};

// Seen from behind the glider.
class GliderGame : public flight::GhostGame {
public:
    GliderGame() : GhostGame("GLIDER", Theme, 0.25F)
    {
    }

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
    std::string summary() const override
    {
        return std::to_string(_rules.passed()) + (_rules.passed() == 1 ? " ring" : " rings");
    }

private:
    void drawRing(lgfx::LGFX_Sprite& canvas, const Ring& ring, bool next) const;
    void drawArrow(lgfx::LGFX_Sprite& canvas) const;
    void drawWind(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    flight::Camera _camera;
    float _time = 0.0F;
    // The camera turns a little later than the glider.
    float _view_heading = 0.0F;
    float _view_pitch   = 0.0F;
    float _view_bank    = 0.0F;
    float _wind_pause   = 0.0F;
    float _show_points  = 0.0F;
    bool _perfect       = false;
    float _streaks      = 0.0F;
    particles::Particles<32> _sparks;
};

}  // namespace sky_glider
