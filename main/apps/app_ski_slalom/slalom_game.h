/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "slalom_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <array>
#include <cstdint>
#include <string>

namespace ski_slalom {

inline constexpr motion_game::Theme Theme = {
    .background = 0xDCE9F8,
    .surface    = 0xFFFFFF,
    .text       = 0x33507E,
    .secondary  = 0x7089B0,
    .accent     = 0x6E9FDC,
};

// Down the slope, seen from above.
class SlalomGame : public motion_game::MotionGame {
public:
    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        // The last moment can be seen.
        return _rules.over() && _ending <= 0.0F;
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override
    {
        return _rules.finished() ? "Finish!"
                                 : std::to_string(_rules.passed()) + (_rules.passed() == 1 ? " gate" : " gates");
    }

private:
    struct Track {
        float x     = 0.0F;
        float y     = 0.0F;
        float angle = 0.0F;
        // The skis were not on the snow before this one.
        bool first = true;
    };

    int screenY(float y) const;
    void drawTracks(lgfx::LGFX_Sprite& canvas) const;
    void drawGate(lgfx::LGFX_Sprite& canvas, const Gate& gate) const;
    void drawFinish(lgfx::LGFX_Sprite& canvas) const;
    void drawTop(lgfx::LGFX_Sprite& canvas) const;

    Rules _rules;
    std::array<Track, 40> _tracks{};
    std::size_t _next_track = 0;
    float _track_at         = 0.0F;
    float _time             = 0.0F;
    float _snow_pause       = 0.0F;
    float _show_points      = 0.0F;
    float _show_error       = 0.0F;
    float _ending           = 0.0F;
    // On the slope, not on the screen.
    particles::Particles<40> _snow;
};

}  // namespace ski_slalom
