/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/flight/flight_model.h>
#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>

// Rings in the sky, against the clock. No dependency on the display or on the hardware.
namespace sky_glider {

inline constexpr float LongestGame  = 180.0F;
inline constexpr float FirstTime    = 22.0F;
inline constexpr float MostTime     = 30.0F;
inline constexpr float BoostSeconds = 1.6F;
inline constexpr float BoostRest    = 5.0F;

enum Event : std::uint8_t {
    NoEvent = 0,
    Through = 1 << 0,
    // Near the middle.
    Perfect = 1 << 1,
    Lost    = 1 << 2,
    Boosted = 1 << 3,
    // The wind comes from somewhere else.
    NewWind = 1 << 4,
};

struct Ring {
    // Metres.
    float x      = 0.0F;
    float y      = 0.0F;
    float height = 0.0F;
    // Degrees: the way through it.
    float heading = 0.0F;
    float radius  = 1.0F;
};

class Rules {
public:
    // The first is the next to fly through.
    static constexpr std::size_t RingCount = 3;

    Rules();

    void start(std::uint32_t seed);
    std::uint8_t step(float roll, float noseUp, bool boost, float seconds);

    const flight::State& plane() const
    {
        return _plane.state();
    }
    const std::array<Ring, RingCount>& rings() const
    {
        return _rings;
    }
    const flight::Air& wind() const
    {
        return _wind;
    }
    float boostLeft() const
    {
        return _boost;
    }
    // From 0 to 1.
    float boostReady() const;
    float secondsLeft() const
    {
        return _seconds_left;
    }
    bool over() const
    {
        return _over;
    }
    int passed() const
    {
        return _passed;
    }
    // Perfect ones in a row.
    int row() const
    {
        return _row;
    }
    int lastPoints() const
    {
        return _last_points;
    }
    int score() const
    {
        return _score;
    }

private:
    Ring after(const Ring& ring);
    void nextRing();
    void changeWind();

    flight::FlightModel _plane;
    motion_game::Random _random;
    motion_game::Random _wind_random;
    std::array<Ring, RingCount> _rings{};
    flight::Air _wind;
    flight::Air _wind_goal;
    int _made           = 0;
    float _boost        = 0.0F;
    float _boost_rest   = 0.0F;
    float _seconds_left = 0.0F;
    float _time         = 0.0F;
    bool _over          = true;
    int _passed         = 0;
    int _row            = 0;
    int _last_points    = 0;
    int _score          = 0;
};

}  // namespace sky_glider
