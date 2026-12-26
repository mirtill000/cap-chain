/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/flight/flight_model.h>
#include <cstdint>

// One landing, with a wind that is always new. No dependency on the display or on the hardware.
namespace final_approach {

// Metres. The runway goes north from the origin.
inline constexpr float RunwayLength = 480.0F;
inline constexpr float RunwayWidth  = 32.0F;
// Where the wheels should touch.
inline constexpr float AimY         = 90.0F;
inline constexpr float GlideDegrees = 4.0F;
inline constexpr int PowerLevels    = 5;
inline constexpr float LongestGame  = 110.0F;
inline constexpr float RollSeconds  = 3.0F;
inline constexpr float CrashSeconds = 2.0F;

enum class Phase : std::uint8_t {
    Flying,
    Rolling,
    Crashed,
    Over,
};

enum class Outcome : std::uint8_t {
    None,
    Landed,
    TooHard,
    WingDown,
    OffRunway,
    // It flew past the runway, or never came down.
    Missed,
};

enum Event : std::uint8_t {
    NoEvent   = 0,
    Touchdown = 1 << 0,
    Crash     = 1 << 1,
    Stall     = 1 << 2,
};

struct Input {
    // From -1 to 1, positive to the right and with the nose up.
    float roll      = 0.0F;
    float noseUp    = 0.0F;
    int powerChange = 0;
    bool moveFlaps  = false;
};

class Rules {
public:
    Rules();

    void start(std::uint32_t seed);
    std::uint8_t step(const Input& input, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    Outcome outcome() const
    {
        return _outcome;
    }
    const flight::State& plane() const
    {
        return _plane.state();
    }
    int power() const
    {
        return _power;
    }
    bool flaps() const
    {
        return _flaps;
    }
    // The air now, with the gusts.
    const flight::Air& air() const
    {
        return _air;
    }
    float stallSpeed() const
    {
        return _plane.stallSpeed(_flaps);
    }
    // Degrees above the horizon, seen from the place to touch.
    float glide() const;
    // At the touch: metres per second downwards.
    float sink() const
    {
        return _sink;
    }
    int score() const
    {
        return _score;
    }

private:
    std::uint8_t touch();
    std::uint8_t end(Outcome outcome);

    flight::FlightModel _plane;
    Phase _phase     = Phase::Over;
    Outcome _outcome = Outcome::None;
    flight::Air _wind;
    flight::Air _air;
    float _gust_start    = 0.0F;
    float _time          = 0.0F;
    float _phase_seconds = 0.0F;
    int _power           = 3;
    bool _flaps          = false;
    float _sink          = 0.0F;
    int _score           = 0;
};

}  // namespace final_approach
