/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "liars_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/motion/shake.h>
#include <string>

namespace liars_dice {

inline constexpr duo::Theme Theme = {
    .background = 0xD9E5C7,
    .surface    = 0xFAFCF4,
    .text       = 0x3C4F26,
    .secondary  = 0x7C9060,
    .accent     = 0x86A85A,
};

class LiarsGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Lie, or call the lie";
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
    bool rolling() const
    {
        return _rolled && _since_roll < RollSeconds;
    }
    void happen(std::uint8_t events);
    void roll();
    // The next or the last one that can be said, then "Liar!".
    void choose(int direction);
    void confirm();
    void drawMine(lgfx::LGFX_Sprite& canvas) const;
    void drawTheir(lgfx::LGFX_Sprite& canvas) const;
    void drawLast(lgfx::LGFX_Sprite& canvas, int y) const;
    void drawChoice(lgfx::LGFX_Sprite& canvas) const;
    void drawShown(lgfx::LGFX_Sprite& canvas) const;

    static constexpr float RollSeconds = 0.7F;

    Rules _rules;
    motion::ShakeTrigger _shake;
    Bid _choice;
    bool _liar        = false;
    bool _rolled      = false;
    float _since_roll = 0.0F;
    // Since the last thing that happened.
    float _since = 0.0F;
    float _time  = 0.0F;
};

}  // namespace liars_dice
