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

// A paper plane seen from the side: no engine, only rising air. No dependency on the display or on the hardware.
namespace paper_pilot {

inline constexpr float LongestGame    = 180.0F;
inline constexpr float LandedSeconds  = 1.6F;
inline constexpr float HighestThermal = 58.0F;
inline constexpr float WeakestFlick   = 300.0F;
inline constexpr float StrongestFlick = 900.0F;

enum class Phase : std::uint8_t {
    // In the hand.
    Ready,
    Flying,
    Landed,
    Over,
};

enum Event : std::uint8_t {
    NoEvent = 0,
    Thrown  = 1 << 0,
    // Into the rising air.
    Lifted = 1 << 1,
    Stall  = 1 << 2,
    Ground = 1 << 3,
};

// Air that goes up, or down with a negative strength.
struct Current {
    // Metres, from the left side.
    float x        = 0.0F;
    float width    = 0.0F;
    float strength = 0.0F;
};

class Rules {
public:
    static constexpr std::size_t CurrentCount = 8;

    Rules();

    void start(std::uint32_t seed);
    // A flick throws the plane, in degrees per second. 0 for none.
    std::uint8_t step(float noseUp, float flick, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    // Along the way, height above the sea, pitch in degrees.
    float x() const
    {
        return _plane.state().y;
    }
    float height() const
    {
        return _plane.state().height;
    }
    const flight::State& plane() const
    {
        return _plane.state();
    }
    float ground(float x) const;
    // How fast the air goes up here.
    float lift(float x, float height) const;
    const std::array<Current, CurrentCount>& currents() const
    {
        return _currents;
    }
    float time() const
    {
        return _time;
    }
    // Metres.
    int score() const;

private:
    void addCurrent();

    flight::FlightModel _plane;
    motion_game::Random _random;
    std::array<Current, CurrentCount> _currents{};
    std::size_t _next_current = 0;
    float _last_end           = 0.0F;
    bool _down_next           = false;
    std::array<float, 3> _hills{};
    Phase _phase         = Phase::Over;
    float _phase_seconds = 0.0F;
    float _time          = 0.0F;
    bool _lifted         = false;
};

}  // namespace paper_pilot
