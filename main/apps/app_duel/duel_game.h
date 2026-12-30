/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "duel_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/particles/particles.h>
#include <string>

namespace duel {

inline constexpr duo::Theme Theme = {
    .background = 0xFFE7B8,
    .surface    = 0xFFFAF0,
    .text       = 0x70421F,
    .secondary  = 0xA87846,
    .accent     = 0xE8934A,
};

class DuelGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void shown(std::uint32_t now) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Press at the star, not before";
    }
    bool over() const override
    {
        return _rules.phase() == Phase::Over;
    }
    duo::Outcome outcome() const override
    {
        return _rules.points() > _rules.theirPoints() ? duo::Outcome::Won : duo::Outcome::Lost;
    }
    std::string result() const override
    {
        return std::to_string(_rules.points()) + " : " + std::to_string(_rules.theirPoints());
    }

private:
    void drawLand(lgfx::LGFX_Sprite& canvas) const;
    void drawResult(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    std::uint32_t _now     = 0;
    bool _signal_on_canvas = false;
    particles::Particles<30> _sparks;
};

}  // namespace duel
