/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "approach_rules.h"

#include <apps/common/flight/camera.h>
#include <apps/common/flight/ghost_game.h>
#include <apps/common/motion_game/motion_game.h>
#include <cstdint>
#include <string>

namespace final_approach {

inline constexpr motion_game::Theme Theme = {
    .background = 0xCDE7F7,
    .surface    = 0xF8FCFE,
    .text       = 0x345472,
    .secondary  = 0x6B8AA6,
    .accent     = 0x79AED6,
};

// Seen from the cockpit. The small ring shows where the plane really goes, with the wind.
class ApproachGame : public flight::GhostGame {
public:
    ApproachGame() : GhostGame("APPROACH", Theme, 0.25F)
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
    // With the mark.
    std::string scoreText(int score) const override;
    std::string summary() const override;

private:
    void drawAirport(lgfx::LGFX_Sprite& canvas) const;
    void drawAim(lgfx::LGFX_Sprite& canvas) const;
    void drawBeacon(lgfx::LGFX_Sprite& canvas) const;
    void drawGlide(lgfx::LGFX_Sprite& canvas) const;
    void drawWind(lgfx::LGFX_Sprite& canvas) const;
    void drawInstruments(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    flight::Camera _camera;
    float _time         = 0.0F;
    float _engine_pause = 0.0F;
    float _alarm_pause  = 0.0F;
    // Height already announced.
    int _called = 0;
};

}  // namespace final_approach
