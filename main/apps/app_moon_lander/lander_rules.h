/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>

// A landing after the other, on a moon that is always new. No dependency on the display or on the hardware.
namespace moon_lander {

inline constexpr float GameSeconds = 130.0F;
inline constexpr float WorldWidth  = 480.0F;
inline constexpr float WorldHeight = 240.0F;
inline constexpr int Landers       = 3;
inline constexpr float ShowSeconds = 2.4F;
// The feet, from the center.
inline constexpr float FootX = 11.0F;
inline constexpr float FootY = 13.0F;
// A landing is good up to these.
inline constexpr float SafeDown  = 30.0F;
inline constexpr float SafeSide  = 14.0F;
inline constexpr float SafeAngle = 14.0F;

enum class Phase : std::uint8_t {
    Flying,
    Landed,
    Crashed,
    Over,
};

enum class Fault : std::uint8_t {
    None,
    TooFast,
    Tilted,
    NoPad,
};

enum Event : std::uint8_t {
    NoEvent   = 0,
    Touchdown = 1 << 0,
    Crash     = 1 << 1,
    NewMoon   = 1 << 2,
    // The tank is empty now.
    Dry = 1 << 3,
};

struct Pad {
    float x     = 0.0F;
    float width = 0.0F;
    float y     = 0.0F;
    int times   = 1;
};

class Rules {
public:
    static constexpr std::size_t PointCount = 49;
    static constexpr float PointStep        = WorldWidth / static_cast<float>(PointCount - 1);

    void start(std::uint32_t seed);
    // Tilt from -1 to 1.
    std::uint8_t step(float tilt, bool engine, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    float phaseSeconds() const
    {
        return _phase_seconds;
    }
    Fault fault() const
    {
        return _fault;
    }
    float x() const
    {
        return _x;
    }
    float y() const
    {
        return _y;
    }
    float speedX() const
    {
        return _speed_x;
    }
    float speedY() const
    {
        return _speed_y;
    }
    // Degrees, clockwise.
    float angle() const
    {
        return _angle;
    }
    bool burning() const
    {
        return _burning;
    }
    float fuel() const
    {
        return _fuel;
    }
    bool safeSpeed() const;
    bool safeAngle() const;
    const std::array<Pad, 3>& pads() const
    {
        return _pads;
    }
    float groundPoint(std::size_t index) const
    {
        return _ground[index];
    }
    float ground(float x) const;
    int landers() const
    {
        return _landers;
    }
    int landings() const
    {
        return _landings;
    }
    // Parts of the last landing, each from 0 to 1.
    float softness() const
    {
        return _softness;
    }
    int lastPoints() const
    {
        return _last_points;
    }
    int score() const
    {
        return _score;
    }
    float secondsLeft() const
    {
        return _seconds_left;
    }

private:
    void change(Phase phase);
    void nextMoon();
    void layGround();
    std::uint8_t touch();
    std::uint8_t crash(Fault fault);

    motion_game::Random _random;
    std::array<float, PointCount> _ground{};
    std::array<Pad, 3> _pads{};
    Phase _phase         = Phase::Flying;
    Fault _fault         = Fault::None;
    float _phase_seconds = 0.0F;
    float _x             = 0.0F;
    float _y             = 0.0F;
    float _speed_x       = 0.0F;
    float _speed_y       = 0.0F;
    float _angle         = 0.0F;
    float _fuel          = 1.0F;
    float _gravity       = 0.0F;
    float _softness      = 0.0F;
    float _seconds_left  = GameSeconds;
    int _landers         = Landers;
    int _landings        = 0;
    int _last_points     = 0;
    int _score           = 0;
    bool _burning        = false;
};

}  // namespace moon_lander
