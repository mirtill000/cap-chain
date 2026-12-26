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

// A cup of tea that slides along a path when the device is tilted. The tea is a damped spring moved by the changes of
// speed of the cup. Places are pixels, x to the right and y down. No dependency on the device.
namespace tea_time {

inline constexpr float CupRadius   = 22.0F;
inline constexpr float GameSeconds = 120.0F;
// Between two points of the path.
inline constexpr float PathStep = 12.0F;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

enum class Phase : std::uint8_t {
    Carrying,
    // The guest has the cup.
    Served,
    // No tea is left.
    Empty,
    Over,
};

// More than one can happen in a step.
enum Event : std::uint8_t {
    NoEvent   = 0,
    Bump      = 1U << 0U,
    Spill     = 1U << 1U,
    Delivered = 1U << 2U,
    Emptied   = 1U << 3U,
    NewCup    = 1U << 4U,
};

class Rules {
public:
    static constexpr std::size_t MaxPoints = 90;

    void start(std::uint32_t seed);
    // Tilt from -1 to 1: positive slides to the right, and down. Returns the events.
    std::uint8_t step(float tiltX, float tiltY, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    // Seconds in this phase.
    float phaseSeconds() const
    {
        return _phase_seconds;
    }
    Vector cup() const
    {
        return _cup;
    }
    Vector speed() const
    {
        return _speed;
    }
    // Where the tea leans. It gets over the rim at a length of rim().
    Vector slosh() const
    {
        return _slosh;
    }
    // Lower with more tea.
    float rim() const;
    // From 0 to 1.
    float tea() const
    {
        return _tea;
    }
    // Middle of the path, from the start to the guest.
    const Vector& point(std::size_t index) const
    {
        return _path[index];
    }
    std::size_t pointCount() const
    {
        return _path_length;
    }
    // Point of the path nearest to the cup.
    std::size_t nearest() const
    {
        return _nearest;
    }
    float halfWidth() const
    {
        return _half_width;
    }
    // Cups that arrived.
    int served() const
    {
        return _served;
    }
    // Points of the last cup.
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
    void nextCup();
    void layPath();
    bool keepOnPath();
    void change(Phase phase);

    motion_game::Random _random;
    Phase _phase         = Phase::Over;
    float _phase_seconds = 0.0F;
    std::array<Vector, MaxPoints> _path{};
    std::size_t _path_length = 0;
    std::size_t _nearest     = 0;
    float _half_width        = 0.0F;
    Vector _cup;
    Vector _speed;
    Vector _slosh;
    Vector _slosh_speed;
    float _tea          = 1.0F;
    int _cups           = 0;
    int _served         = 0;
    int _last_points    = 0;
    int _score          = 0;
    float _seconds_left = 0.0F;
};

}  // namespace tea_time
