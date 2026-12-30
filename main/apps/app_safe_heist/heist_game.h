/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_safe_cracker/safe_cracker_game.h>
#include <apps/common/duo_game/duo_game.h>
#include <memory>
#include <string>

namespace safe_heist {

inline constexpr duo::Theme Theme = {
    .background = 0xDDDDF2,
    .surface    = 0xF9F9FF,
    .text       = 0x3E3F73,
    .secondary  = 0x7C7DAF,
    .accent     = 0x8E90CE,
};

// One turns the dial without a hint, the other one feels the clicks and tells when. They win together.
class HeistGame : public duo::DuoGame {
public:
    HeistGame();
    ~HeistGame() override;

    void prepare(const duo::Round& round) override;
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void receiveState(const duo::Message& message) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return _turns ? "Turn slowly, OK when told" : "Strong click? Say stop!";
    }
    bool over() const override
    {
        return _over;
    }
    duo::Outcome outcome() const override
    {
        return duo::Outcome::Together;
    }
    std::string result() const override
    {
        return std::to_string(_score);
    }
    std::string summary() const override
    {
        return std::string(_caught ? "Caught, " : "Time is up, ") + std::to_string(_opened) +
               (_opened == 1 ? " safe" : " safes");
    }

private:
    void click(float closeness, bool on_number);
    void tell(std::uint8_t events, duo::Line& line);
    void drawListener(lgfx::LGFX_Sprite& canvas) const;

    std::unique_ptr<safe_cracker::SafeCrackerGame> _safe;
    // This player has the dial.
    bool _turns  = true;
    bool _over   = false;
    bool _caught = false;
    int _score   = 0;
    int _opened  = 0;
    float _time  = 0.0F;

    // Who turns: clicks so far, and how long ago the other one said stop.
    std::uint8_t _clicks = 0;
    float _stop_left     = 0.0F;
    int _steps           = 0;

    // Who feels: what the other one told.
    bool _heard        = false;
    std::uint8_t _last = 0;
    float _strength    = 0.0F;
    float _since_click = 9.0F;
    float _alarm       = 0.0F;
    int _found         = 0;
    int _seconds       = 0;
    float _news_left   = 0.0F;
    const char* _news  = "";
};

}  // namespace safe_heist
