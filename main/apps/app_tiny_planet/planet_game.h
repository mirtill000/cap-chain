/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "planet_look.h"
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
    PlanetGame();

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
    // The looks of the planet: the last one seen, when it is not locked, is the one that plays.
    int titlePages() const override
    {
        return static_cast<int>(Looks.size());
    }
    void drawTitlePage(lgfx::LGFX_Sprite& canvas, int page) override;
    void save() override;

private:
    void showEvents(std::uint8_t events);
    void drawStars(lgfx::LGFX_Sprite& canvas) const;
    void drawBodies(lgfx::LGFX_Sprite& canvas, bool large) const;
    void drawPlanet(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    float _time             = 0.0F;
    int _record             = 0;
    std::size_t _look       = 0;
    std::size_t _saved_look = 0;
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
