/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pilot_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <apps/common/particles/particles.h>
#include <string>

namespace blind_pilot {

inline constexpr duo::Theme Theme = {
    .background = 0xC6E3DC,
    .surface    = 0xF6FCFA,
    .text       = 0x22504A,
    .secondary  = 0x62918A,
    .accent     = 0x58A898,
};

// One steers and the other one has the chart, then they change.
class PilotGame : public duo::DuoGame {
public:
    void prepare(const duo::Round& round) override;
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void receiveState(const duo::Message& message) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return _steers ? "Tilt where you are told" : "Tell the way, OK to light";
    }
    bool over() const override
    {
        return _rules.over();
    }
    duo::Outcome outcome() const override
    {
        return duo::Outcome::Together;
    }
    std::string result() const override;
    std::string summary() const override;

private:
    void happen(std::uint8_t events);
    void drawCabin(lgfx::LGFX_Sprite& canvas) const;
    void drawChart(lgfx::LGFX_Sprite& canvas) const;
    void drawNews(lgfx::LGFX_Sprite& canvas, int y) const;

    Rules _rules;
    particles::Particles<24> _sparks;
    bool _steers      = true;
    int _arrived      = 0;
    int _level        = 0;
    int _steps        = 0;
    float _time       = 0.0F;
    float _beep       = 0.0F;
    float _heading    = -1.5708F;
    const char* _news = nullptr;
    float _news_left  = 0.0F;
    bool _bad_news    = false;
};

}  // namespace blind_pilot
