/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "mail_rules.h"

#include <apps/common/flight/ghost_game.h>
#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <memory>
#include <string>

namespace mail_plane {

inline constexpr motion_game::Theme Theme = {
    .background = 0xBFE4EA,
    .surface    = 0xF7FCFD,
    .text       = 0x2E5B73,
    .secondary  = 0x628BA0,
    .accent     = 0x6FB3C8,
};

// The whole island from above. The parcels fall slowly and go with the wind.
class MailGame : public flight::GhostGame {
public:
    MailGame();
    ~MailGame() override;

    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        return _rules.over();
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override
    {
        return std::to_string(_rules.delivered()) + (_rules.delivered() == 1 ? " parcel" : " parcels");
    }

private:
    void showEvents(std::uint8_t events);
    void drawIsland(lgfx::LGFX_Sprite& canvas) const;
    void drawOrders(lgfx::LGFX_Sprite& canvas) const;
    void drawParcels(lgfx::LGFX_Sprite& canvas) const;
    void drawWind(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    // The island, that does not change during a game. Empty without memory: then it is drawn each time.
    std::unique_ptr<lgfx::LGFX_Sprite> _island;
    float _time         = 0.0F;
    float _engine_pause = 0.0F;
    float _show_points  = 0.0F;
    // The last parcel did not reach a house.
    bool _wasted = false;
    particles::Particles<32> _puffs;
};

}  // namespace mail_plane
