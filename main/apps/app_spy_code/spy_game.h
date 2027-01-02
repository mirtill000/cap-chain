/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "spy_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <string>

namespace spy_code {

inline constexpr duo::Theme Theme = {
    .background = 0xD5D9EA,
    .surface    = 0xF8F9FD,
    .text       = 0x343C63,
    .secondary  = 0x767EA6,
    .accent     = 0x7480BD,
};

class SpyGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Open their safe first";
    }
    bool over() const override
    {
        return _rules.phase() == Phase::Over;
    }
    duo::Outcome outcome() const override;
    std::string result() const override;
    std::string summary() const override;

private:
    bool entering() const
    {
        return _rules.phase() == Phase::Hiding || _rules.phase() == Phase::Trying;
    }
    bool complete() const;
    void happen(std::uint8_t events);
    void confirm();
    void drawKeys(lgfx::LGFX_Sprite& canvas, int y) const;
    void drawPlaces(lgfx::LGFX_Sprite& canvas, int y) const;
    void drawTries(lgfx::LGFX_Sprite& canvas) const;
    void drawClock(lgfx::LGFX_Sprite& canvas) const;
    void drawCodes(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    // 0 is still empty.
    Code _dial{};
    // After the last one there is the button.
    std::size_t _place = 0;
    // Since the last thing that happened.
    float _since = 0.0F;
    float _time  = 0.0F;
};

}  // namespace spy_code
