/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "tug_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/particles/particles.h>
#include <string>

namespace tug_of_worlds {

inline constexpr duo::Theme Theme = {
    .background = 0xD3CFF2,
    .surface    = 0xFAF9FF,
    .text       = 0x443F78,
    .secondary  = 0x7B75B5,
    .accent     = 0x9189D6,
};

class TugGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void receiveState(const duo::Message& message) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Grow, then eat the other";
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
    void happen(std::uint16_t events);
    // On the canvas.
    Vector seen(const Vector& place) const;
    void drawSpace(lgfx::LGFX_Sprite& canvas) const;
    void drawBodies(lgfx::LGFX_Sprite& canvas) const;
    void drawArrow(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    particles::Particles<40> _dust;
    Vector _camera;
    // Pixels for each unit of the rules: everything looks smaller while the planet grows.
    float _zoom       = 1.3F;
    float _time       = 0.0F;
    float _mouth_open = 0.0F;
    float _go_left    = 0.0F;
    float _news_left  = 0.0F;
    int _steps        = 0;
    // Things eaten in a row, for the sound.
    int _row        = 0;
    float _row_left = 0.0F;
    // The one that was larger, for the sound when it changes.
    int _stronger = 0;
};

}  // namespace tug_of_worlds
