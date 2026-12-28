/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "meteor_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace meteor_field {

inline constexpr motion_game::Theme Theme = {
    .background = 0xCFD6F2,
    .surface    = 0xF9FAFF,
    .text       = 0x3B4478,
    .secondary  = 0x7079AE,
    .accent     = 0x8790CE,
};

class MeteorGame : public motion_game::MotionGame {
public:
    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        // The last crash can be seen.
        return _rules.over() && _ending <= 0.0F;
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override
    {
        return _rules.ships() > 0 ? "Time is up" : "Wave " + std::to_string(_rules.wave());
    }

private:
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    particles::Particles<48> _dust;
    float _time        = 0.0F;
    float _ending      = 0.0F;
    float _show_wave   = 0.0F;
    float _show_points = 0.0F;
};

}  // namespace meteor_field
