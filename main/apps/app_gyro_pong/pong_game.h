/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pong_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace gyro_pong {

inline constexpr motion_game::Theme Theme = {
    .background = 0xFFE0C2,
    .surface    = 0xFFF8F0,
    .text       = 0x7A4320,
    .secondary  = 0xB27B52,
    .accent     = 0xEF934E,
};

// The paddle is still on the screen, at the bottom. The rest of the field turns against the device, so that the player
// sees it still.
class PongGame : public motion_game::MotionGame {
public:
    PongGame();
    ~PongGame() override;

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
    static constexpr std::size_t TrailLength = 6;

    void playSounds(std::uint8_t events) const;
    void drawField(lgfx::LGFX_Sprite& canvas) const;
    void drawBall(lgfx::LGFX_Sprite& canvas) const;
    void drawScore(lgfx::LGFX_Sprite& canvas);

    Rules _rules;
    // The parts that never move.
    std::unique_ptr<lgfx::LGFX_Sprite> _field;
    std::unique_ptr<lgfx::LGFX_Sprite> _number;
    float _angle      = 0.0F;
    float _time       = 0.0F;
    float _pulse_left = 0.0F;
    int _steps        = 0;
    std::array<Vector, TrailLength> _trail{};
    // In the places of the field.
    particles::Particles<40> _sparks;
};

}  // namespace gyro_pong
