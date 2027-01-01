/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Two planets in the same round space: each one eats what is smaller than itself, until it can eat the other one. Both
// devices know where everything is from the same seed and the same clock. Each one moves only its own planet, decides
// what it eats or hits, and whether it was eaten, so that a slow radio never takes away what its player has seen. The
// host alone gives the points. Places are from the center of the space, the same on both. No dependency on the
// hardware.
namespace tug_of_worlds {

inline constexpr float SpaceRadius = 300.0F;
inline constexpr float LastSpace   = 120.0F;
inline constexpr float FirstRadius = 12.0F;
inline constexpr float LeastRadius = 8.0F;
inline constexpr float HurtSeconds = 1.5F;
inline constexpr float BoutSeconds = 75.0F;
inline constexpr float DashSeconds = 0.5F;
inline constexpr float GrowSeconds = 0.8F;
// The other one is eaten when it is this much smaller.
inline constexpr float Larger    = 1.12F;
inline constexpr int PointsToWin = 2;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct Planet {
    Vector place;
    Vector speed;
    float radius = FirstRadius;
};

// A small world. Where it is depends only on the seed, on how many were here before, and on the clock.
struct Body {
    Vector anchor;
    float radius = 0.0F;
    // It goes around its place.
    float orbit         = 0.0F;
    float turn          = 0.0F;
    float phase         = 0.0F;
    float since         = 0.0F;
    std::uint8_t look   = 0;
    std::uint8_t serial = 0;
};

enum class Phase : std::uint8_t {
    Ready,
    Playing,
    // Somebody was eaten, or the time is up.
    Decided,
    Over,
};

enum Event : std::uint16_t {
    Go       = 1U << 0U,
    Ate      = 1U << 1U,
    TheyAte  = 1U << 2U,
    Hit      = 1U << 3U,
    Dashed   = 1U << 4U,
    TheyDash = 1U << 5U,
    Won      = 1U << 6U,
    Lost     = 1U << 7U,
    Ended    = 1U << 8U,
    // The space has begun to close.
    Closing = 1U << 9U,
};

using Bytes = std::vector<std::uint8_t>;

class Rules {
public:
    static constexpr std::size_t BodyCount = 42;

    void start(std::uint32_t seed, bool host);
    // The tilt goes from -1 to 1. A dash costs a part of the planet.
    std::uint16_t step(Vector tilt, bool dash, float seconds);

    // For the other device. What must arrive, once and in order: to be called until it is empty.
    std::optional<Bytes> takeNews();
    // The last one counts.
    Bytes state() const;
    std::uint16_t receive(const Bytes& news);
    void receiveState(const Bytes& state);

    Phase phase() const
    {
        return _phase;
    }
    const Planet& mine() const
    {
        return _mine;
    }
    const Planet& their() const
    {
        return _their;
    }
    const std::array<Body, BodyCount>& bodies() const
    {
        return _bodies;
    }
    Vector placeOf(const Body& body) const;
    // From 0, not there yet, to 1.
    float grown(const Body& body) const;
    bool edible(const Body& body) const
    {
        return body.radius <= _mine.radius;
    }
    bool canEatThem() const
    {
        return _mine.radius >= _their.radius * Larger;
    }
    bool theyCanEat() const
    {
        return _their.radius >= _mine.radius * Larger;
    }
    // How large the space still is.
    float space() const;
    bool hurt() const
    {
        return _hurt > 0.0F;
    }
    bool dashing() const
    {
        return _dash > 0.0F;
    }
    bool canDash() const;
    const Body& lastBody() const
    {
        return _last;
    }
    const Vector& lastPlace() const
    {
        return _last_place;
    }
    // Seconds in this phase.
    float seconds() const
    {
        return _seconds;
    }
    float secondsLeft() const;
    // In Decided: whether the point is of this player, and whether somebody was eaten.
    bool boutWon() const
    {
        return _bout_won;
    }
    bool eaten() const
    {
        return _eaten;
    }
    int points() const
    {
        return _points;
    }
    int theirPoints() const
    {
        return _their_points;
    }
    bool won() const
    {
        return _points >= PointsToWin;
    }

private:
    void newBout();
    void place(std::size_t index, std::uint8_t serial, float since);
    void move(Vector tilt, float seconds);
    std::uint16_t eat();
    std::uint16_t decide(bool won, bool eaten);

    std::array<Body, BodyCount> _bodies{};
    Body _last;
    Vector _last_place;
    Planet _mine;
    Planet _their;
    std::vector<Bytes> _news;
    std::uint32_t _seed = 1;
    Phase _phase        = Phase::Over;
    float _seconds      = 0.0F;
    float _hurt         = 0.0F;
    float _dash         = 0.0F;
    float _dash_wait    = 0.0F;
    Vector _dash_to;
    int _bout         = 0;
    int _points       = 0;
    int _their_points = 0;
    bool _host        = true;
    bool _bout_won    = false;
    bool _eaten       = false;
    // This one was eaten, and the host has not said it yet.
    bool _gone = false;
};

}  // namespace tug_of_worlds
