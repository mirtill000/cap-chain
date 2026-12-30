/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "visit_rules.h"

#include <apps/common/duo_game/duo_game.h>
#include <string>

namespace pet_visit {

inline constexpr duo::Theme Theme = {
    .background = 0xDDEFD3,
    .surface    = 0xFBFDF6,
    .text       = 0x3F5B33,
    .secondary  = 0x769467,
    .accent     = 0x8FBF78,
};

// Not a match: the pets meet, on one device or on the other.
class VisitGame : public duo::DuoGame {
public:
    void start(const duo::Round& round, std::uint32_t now) override;
    void step(const duo::Controls& controls, duo::Line& line) override;
    void receive(const duo::Message& message, duo::Line& line) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    std::string hint() const override
    {
        return "Send your pet to the other";
    }
    bool over() const override
    {
        return false;
    }
    duo::Outcome outcome() const override
    {
        return duo::Outcome::Together;
    }
    std::string result() const override
    {
        return {};
    }
    void alone() override;

private:
    // Where one of the two is on the screen: from 0, on its place, to 1, out of it.
    struct Walk {
        float place = 1.0F;
        bool here   = false;

        void step(float seconds);
        bool visible() const
        {
            return place < 1.0F;
        }
    };

    void press();
    void say(std::string text);
    void live(std::uint32_t now);
    void save();
    void drawPet(lgfx::LGFX_Sprite& canvas, const pet::Pet& pet, const Walk& walk, int side) const;

    Visit _visit;
    bool _loaded = false;
    Walk _own_walk;
    Walk _guest_walk;
    // It is still seen while it goes away.
    pet::Pet _last_guest;
    int _selected          = 0;
    float _time            = 0.0F;
    float _treat_left      = 0.0F;
    float _ball_left       = 0.0F;
    float _message_left    = 0.0F;
    std::uint32_t _live_at = 0;
    std::string _message;
};

}  // namespace pet_visit
