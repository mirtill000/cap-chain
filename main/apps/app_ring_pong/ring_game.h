/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "ring_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/particles/particles.h>
#include <array>
#include <memory>
#include <string>

namespace ring_pong {

inline constexpr duo::Theme Theme = {
    .background = 0xD5E9D9,
    .surface    = 0xF8FDF8,
    .text       = 0x2C5A45,
    .secondary  = 0x6A9680,
    .accent     = 0x74B98F,
};

// As in Gyro Pong the own paddle is still at the bottom, and the field turns against the device.
class RingGame : public duo::DuoGame {
public:
    RingGame();
    ~RingGame() override;

    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void receiveState(const duo::Message& message) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Turn it to move your paddle";
    }
    bool over() const override
    {
        return _rules.phase() == Phase::Over;
    }
    duo::Outcome outcome() const override
    {
        return _rules.won() ? duo::Outcome::Won : duo::Outcome::Lost;
    }
    std::string result() const override
    {
        return std::to_string(_rules.points()) + " : " + std::to_string(_rules.theirPoints());
    }

private:
    static constexpr std::size_t TrailLength = 6;

    void happen(std::uint8_t events);
    void drawField(lgfx::LGFX_Sprite& canvas) const;
    void drawScore(lgfx::LGFX_Sprite& canvas);
    void drawBall(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    std::unique_ptr<lgfx::LGFX_Sprite> _field;
    std::unique_ptr<lgfx::LGFX_Sprite> _number;
    // Of the field on the screen: the paddle of this player is always at the bottom.
    float _angle       = 0.0F;
    float _their_goal  = 0.0F;
    float _their_angle = 0.0F;
    float _pulse       = 0.0F;
    float _their_pulse = 0.0F;
    int _steps         = 0;
    std::array<Vector, TrailLength> _trail{};
    particles::Particles<36> _sparks;
};

}  // namespace ring_pong
