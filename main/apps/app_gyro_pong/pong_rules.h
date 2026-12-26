/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// A ball in a round field that does not move, and a paddle on its border that turns with the device.
// Places are pixels from the center, x to the right and y down as seen by the player. No dependency on the device.
namespace gyro_pong {

inline constexpr float BallRadius  = 7.0F;
inline constexpr float HitRadius   = 91.0F;
inline constexpr float FieldRadius = HitRadius + BallRadius;
// Half of the arc closed by the wall, at the top of the field.
inline constexpr float WallDegrees = 74.0F;
inline constexpr float StarRadius  = 11.0F;
inline constexpr float GameSeconds = 180.0F;
inline constexpr int Lives         = 3;
inline constexpr int HitPoints     = 10;
inline constexpr int StarPoints    = 30;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

enum class Phase : std::uint8_t {
    // The ball waits in the center.
    Serving,
    Flying,
    // The ball leaves the field.
    Lost,
    Over,
};

// More than one can happen in a step.
enum Event : std::uint8_t {
    NoEvent  = 0,
    Served   = 1U << 0U,
    Hit      = 1U << 1U,
    WallHit  = 1U << 2U,
    Star     = 1U << 3U,
    Missed   = 1U << 4U,
    LastLost = 1U << 5U,
    TimeOver = 1U << 6U,
};

class Rules {
public:
    void start(std::uint32_t seed);
    // Angle of the device in degrees, positive clockwise. Returns the events.
    std::uint8_t step(float angle, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    Vector ball() const
    {
        return _ball;
    }
    Vector direction() const
    {
        return _direction;
    }
    // Pixels per second.
    float speed() const;
    // Half of the arc of the paddle.
    float paddleDegrees() const;
    // Angle of the device that puts the paddle where the ball arrives. Only when it goes towards the open side.
    float landing() const
    {
        return _landing;
    }
    bool approaching() const
    {
        return _phase == Phase::Flying && !_to_wall;
    }
    // From 0 to 1 while serving.
    float serveProgress() const;
    Vector star() const
    {
        return _star;
    }
    int lives() const
    {
        return _lives;
    }
    int hits() const
    {
        return _hits;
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
    float random(float from, float to);
    void serve(float angle);
    void placeStar();
    // Towards a point of the border, in degrees clockwise from the top.
    void aim(float degrees);
    void bounceOnPaddle(float offset);
    void bounceOnWall(float angle);

    std::uint32_t _random = 1;
    Phase _phase          = Phase::Over;
    Vector _ball;
    Vector _direction;
    Vector _star;
    bool _to_wall        = false;
    float _landing       = 0.0F;
    int _lives           = 0;
    int _hits            = 0;
    int _score           = 0;
    float _pace          = 1.0F;
    float _phase_seconds = 0.0F;
    float _seconds_left  = 0.0F;
};

}  // namespace gyro_pong
