/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "sumo_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/particles/particles.h>
#include <string>

namespace sumo {

inline constexpr duo::Theme Theme = {
    .background = 0xF7DCD3,
    .surface    = 0xFFF8F1,
    .text       = 0x6B3A34,
    .secondary  = 0xA9766C,
    .accent     = 0xDE8F7A,
};

class SumoGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void receiveState(const duo::Message& message) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Tilt to push, OK to dash";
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
    void happen(std::uint8_t events);

    Rules _rules;
    float _go_left = 0.0F;
    float _shake   = 0.0F;
    int _steps     = 0;
    particles::Particles<36> _sparks;
};

}  // namespace sumo
