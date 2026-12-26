/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "planet_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <string>

namespace tiny_planet {

inline constexpr motion_game::Theme Theme = {
    .background = 0xCDC8F0,
    .surface    = 0xFAF9FF,
    .text       = 0x443F78,
    .secondary  = 0x7B75B5,
    .accent     = 0x9189D6,
};

// The planet stays in the middle, and everything looks smaller while it grows.
class PlanetGame : public motion_game::MotionGame {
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
    std::string scoreText(int score) const override
    {
        return std::to_string(score) + " km";
    }
    std::string summary() const override;

private:
    void showEvents(std::uint8_t events);
    void drawStars(lgfx::LGFX_Sprite& canvas) const;
    void drawBodies(lgfx::LGFX_Sprite& canvas, bool large) const;
    void drawPlanet(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    float _time = 0.0F;
    // Pixels for each unit of the rules.
    float _scale = 1.0F;
    // Middle of the screen among the stars, in pixels.
    Vector _sky;
    // Things eaten in a row, for the sound.
    int _row          = 0;
    float _row_left   = 0.0F;
    float _mouth_open = 0.0F;
    particles::Particles<40> _dust;
};

}  // namespace tiny_planet
