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

// A planet that grows with what it attracts. No dependency on the display or on the hardware.
namespace tiny_planet {

inline constexpr float GameSeconds    = 120.0F;
inline constexpr float FirstRadius    = 1.0F;
inline constexpr float SmallestRadius = 0.5F;
inline constexpr float PullSeconds    = 1.0F;
inline constexpr float PullRest       = 5.0F;
inline constexpr float HurtSeconds    = 1.5F;
// How far gravity reaches, in radiuses of the planet.
inline constexpr float Reach     = 3.2F;
inline constexpr float PullReach = 5.0F;

enum Event : std::uint8_t {
    NoEvent = 0,
    Grown   = 1 << 0,
    Hit     = 1 << 1,
    Pulled  = 1 << 2,
};

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct Body {
    // Zero when it is not there.
    float radius = 0.0F;
    // From the center of the planet.
    Vector place;
    Vector speed;
    std::uint8_t look = 0;
};

class Rules {
public:
    static constexpr std::size_t BodyCount = 22;

    void start(std::uint32_t seed);
    // Tilt from -1 to 1. Pull makes gravity stronger for a moment.
    std::uint8_t step(float tiltX, float tiltY, bool pull, float seconds);

    float radius() const
    {
        return _radius;
    }
    // In all, for the background.
    const Vector& travelled() const
    {
        return _travelled;
    }
    const Vector& speed() const
    {
        return _speed;
    }
    const std::array<Body, BodyCount>& bodies() const
    {
        return _bodies;
    }
    bool edible(const Body& body) const
    {
        return body.radius <= _radius;
    }
    // Just hit: nothing can hurt.
    bool hurt() const
    {
        return _hurt > 0.0F;
    }
    float pullLeft() const
    {
        return _pull;
    }
    // From 0 to 1, when gravity can be stronger again.
    float pullReady() const
    {
        return _pull > 0.0F ? 0.0F : 1.0F - _pull_rest / PullRest;
    }
    // The last thing that was eaten, or that hit.
    const Body& lastBody() const
    {
        return _last;
    }
    int eaten() const
    {
        return _eaten;
    }
    float secondsLeft() const
    {
        return _seconds_left;
    }
    bool over() const
    {
        return _over;
    }
    // Kilometers across.
    int score() const;

private:
    float difficulty() const;
    void add(Body& body, bool anywhere);

    motion_game::Random _random;
    std::array<Body, BodyCount> _bodies{};
    Body _last;
    float _radius = FirstRadius;
    Vector _speed;
    Vector _travelled;
    float _hurt         = 0.0F;
    float _pull         = 0.0F;
    float _pull_rest    = 0.0F;
    float _seconds_left = GameSeconds;
    int _eaten          = 0;
    bool _over          = false;
};

}  // namespace tiny_planet
