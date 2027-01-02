/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// A hole that moves under a city. What is smaller than it falls in, and makes it larger: benches, then cars, houses
// and towers. No dependency on the display or on the hardware.
namespace black_hole {

inline constexpr float GameSeconds  = 90.0F;
inline constexpr float ClockSeconds = 6.0F;
inline constexpr float FallSeconds  = 0.45F;
// Metres. The city goes from minus half to half.
inline constexpr int BlocksAcross  = 6;
inline constexpr float BlockEvery  = 30.0F;
inline constexpr float StreetWide  = 8.0F;
inline constexpr float CityHalf    = BlockEvery * BlocksAcross / 2.0F;
inline constexpr float FirstRadius = 1.0F;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

// From the smallest.
enum class Kind : std::uint8_t {
    Cone,
    Clock,
    Bench,
    Bush,
    Tree,
    Car,
    Van,
    Fountain,
    House,
    Block,
    Tower,
};

inline constexpr std::size_t Kinds = 11;

struct Shape {
    // The radius that the hole must have.
    float needs;
    // Half sizes, in metres, when it is not turned.
    float across;
    float along;
    float height;
    int points;
};

const Shape& shapeOf(Kind kind);

struct Thing {
    Vector place;
    // Along the streets, in metres per second.
    Vector speed;
    Kind kind = Kind::Cone;
    // Across and along change places.
    bool turned = false;
    // Which of its colors.
    std::uint8_t look = 0;
    bool gone         = false;
    // From 0 to 1 while it goes down.
    float fallen = 0.0F;
};

// What is in the middle of a block.
enum class Ground : std::uint8_t {
    Paved,
    Garden,
    Park,
};

enum Event : std::uint8_t {
    NoEvent = 0,
    Small   = 1U << 0U,
    Large   = 1U << 1U,
    Time    = 1U << 2U,
    // Something else fits from now on: see newest().
    Grown = 1U << 3U,
    // Nothing is left.
    Cleared = 1U << 4U,
};

class Rules {
public:
    Rules();

    void start(std::uint32_t seed);
    // The tilt from -1 to 1, to the right and downwards.
    std::uint8_t step(const Vector& tilt, float seconds);

    const Vector& place() const
    {
        return _place;
    }
    const Vector& speed() const
    {
        return _speed;
    }
    float radius() const
    {
        return _radius;
    }
    const std::vector<Thing>& things() const
    {
        return _things;
    }
    Ground ground(int column, int row) const
    {
        return _grounds[static_cast<std::size_t>(row * BlocksAcross + column)];
    }
    bool fits(Kind kind) const
    {
        return _radius >= shapeOf(kind).needs;
    }
    // The largest that fits.
    Kind newest() const
    {
        return _newest;
    }
    // From 0 to 1, towards the next one that will fit.
    float towardsNext() const;
    float secondsLeft() const
    {
        return _seconds_left;
    }
    bool over() const
    {
        return _seconds_left <= 0.0F;
    }
    int score() const
    {
        return _score;
    }
    int swallowed() const
    {
        return _swallowed;
    }
    std::size_t left() const
    {
        return _left;
    }

private:
    void add(Kind kind, float x, float y, bool turned = false, const Vector& speed = {});
    void build();
    void buildBlock(const Vector& middle, Ground& ground);
    void drive(Thing& thing, float seconds) const;
    std::uint8_t swallow(Thing& thing);

    motion_game::Random _random;
    std::vector<Thing> _things;
    std::array<Ground, static_cast<std::size_t>(BlocksAcross* BlocksAcross)> _grounds{};
    Vector _place;
    Vector _speed;
    float _radius       = FirstRadius;
    float _seconds_left = 0.0F;
    Kind _newest        = Kind::Clock;
    // What was swallowed, and the same with the seconds that were left.
    int _mass         = 0;
    int _score        = 0;
    int _swallowed    = 0;
    std::size_t _left = 0;
};

}  // namespace black_hole
