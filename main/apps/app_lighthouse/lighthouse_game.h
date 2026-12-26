/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "lighthouse_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <memory>
#include <string>

namespace lighthouse {

inline constexpr motion_game::Theme Theme = {
    .background = 0xCDD0EF,
    .surface    = 0xF8F8FF,
    .text       = 0x3C4178,
    .secondary  = 0x757BB4,
    .accent     = 0x7C85CC,
};

// The light always points to the top of the screen. Sea, land and boats turn against the device, so that the player
// sees them still.
class LighthouseGame : public motion_game::MotionGame {
public:
    LighthouseGame();
    ~LighthouseGame() override;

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
    void drawSea(lgfx::LGFX_Sprite& canvas) const;
    void drawBoat(lgfx::LGFX_Sprite& canvas, const Boat& boat) const;

    Rules _rules;
    // The parts that never move.
    std::unique_ptr<lgfx::LGFX_Sprite> _sea;
    float _angle = 0.0F;
    float _time  = 0.0F;
    // Of the light as it is drawn: it follows the real one.
    float _beam_degrees = Narrow.degrees;
    float _beam_reach   = Narrow.reach;
    // In the places of the sea.
    particles::Particles<40> _sparks;
};

}  // namespace lighthouse
