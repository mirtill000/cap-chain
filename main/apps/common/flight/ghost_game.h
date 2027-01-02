/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "camera.h"
#include "ghost_track.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <memory>
#include <optional>

namespace flight {

// The plane of that time from behind, as large as it is from here. Wings in metres, from tip to tip.
void drawGhost(lgfx::LGFX_Sprite& canvas, const Projection& seen, float bank, float wings);

// A flying game that remembers its best flight. Beside the title there is a second page: the same sky as that time,
// with the plane of that time in it. What is flown in a new sky can become the best one too.
class GhostGame : public motion_game::MotionGame {
public:
    // The name of the file has at most eight characters.
    GhostGame(const char* name, const motion_game::Theme& theme, float unit);

    int titlePages() const override
    {
        return _best->empty() ? 0 : 1;
    }
    void drawTitlePage(lgfx::LGFX_Sprite& canvas, int page) override;
    void choosePage(int page) override
    {
        _racing = page > 0;
    }
    // Takes the results of what was read.
    void idle() override
    {
        _worker.poll();
    }
    void save() override;

protected:
    // What start() gives to the rules: that of the best flight, or a new one.
    std::uint32_t beginFlight(std::uint32_t seed);
    // At each step of the flight.
    void follow(const TrackPoint& point);
    bool racing() const
    {
        return _flying_race;
    }
    // Where it was after the same time. Empty without a race, before the start and after its end.
    std::optional<TrackPoint> ghost() const;
    const Track& best() const
    {
        return *_best;
    }
    // How many points more than it, or less. Nothing without a race.
    void drawGap(lgfx::LGFX_Sprite& canvas, int x, int y) const;

private:
    const char* _name;
    const motion_game::Theme& _theme;
    Track _now;
    // Shared with the task that reads it.
    std::shared_ptr<Track> _best;
    common::Worker _worker;
    bool _racing      = false;
    bool _flying_race = false;
    bool _kept        = true;
    float _seconds    = 0.0F;
};

}  // namespace flight
