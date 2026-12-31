/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "defuse_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <string>

namespace defuse {

inline constexpr duo::Theme Theme = {
    .background = 0xD2E4EA,
    .surface    = 0xF8FCFD,
    .text       = 0x274F5E,
    .secondary  = 0x6B919E,
    .accent     = 0x5E9FB3,
};

// One has the bomb and the other one the manual, then they change.
class DefuseGame : public duo::DuoGame {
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
        return _holds ? "Say what you see" : "Read the manual aloud";
    }
    bool over() const override
    {
        return _bomb.over();
    }
    duo::Outcome outcome() const override
    {
        return duo::Outcome::Together;
    }
    std::string result() const override;
    std::string summary() const override;

private:
    void touch(const duo::Controls& controls, duo::Line& line);
    void happen(std::uint8_t events);
    void tell(std::uint8_t events, duo::Line& line);
    void drawTop(lgfx::LGFX_Sprite& canvas) const;
    void drawWires(lgfx::LGFX_Sprite& canvas) const;
    void drawKeys(lgfx::LGFX_Sprite& canvas) const;
    void drawLights(lgfx::LGFX_Sprite& canvas) const;
    void drawDial(lgfx::LGFX_Sprite& canvas) const;
    void drawPage(lgfx::LGFX_Sprite& canvas) const;

    Bomb _bomb;
    // This player has the bomb.
    bool _holds  = true;
    int _defused = 0;
    int _level   = 0;
    int _steps   = 0;
    // The wire, the key or the number that is chosen.
    int _chosen = 0;
    // Page of the manual.
    int _page         = 0;
    float _time       = 0.0F;
    float _flash_time = 0.0F;
    float _since      = 9.0F;
    float _wrong_left = 0.0F;
    float _right_left = 0.0F;
};

}  // namespace defuse
