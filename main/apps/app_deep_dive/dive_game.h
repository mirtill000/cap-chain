/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "dive_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace deep_dive {

inline constexpr motion_game::Theme Theme = {
    .background = 0xBFDDE3,
    .surface    = 0xF5FBFC,
    .text       = 0x1F4A5A,
    .secondary  = 0x5E8C9A,
    .accent     = 0x4FA3B5,
};

// Everything is black but what the lamp lights and what the sonar has just touched.
class DiveGame : public motion_game::MotionGame {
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
    void showEvents(std::uint16_t events);
    void drawCave(lgfx::LGFX_Sprite& canvas) const;
    void drawThings(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    particles::Particles<36> _bubbles;
    Vector _camera;
    float _time  = 0.0F;
    float _alarm = 0.0F;
    bool _left   = false;
};

}  // namespace deep_dive
