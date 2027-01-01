/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// A submarine that goes down a dark cave. Its sonar shows the cave for a moment, and wakes up what lives there. Places
// are in pixels, y down. No dependency on the display or on the hardware.
namespace deep_dive {

inline constexpr float MostAir     = 60.0F;
inline constexpr float SubRadius   = 8.0F;
inline constexpr float LampRadius  = 38.0F;
inline constexpr float PingSpeed   = 260.0F;
inline constexpr float PingReach   = 210.0F;
inline constexpr float PingSeconds = 3.6F;
inline constexpr float PingEvery   = 1.2F;
inline constexpr int PearlPoints   = 25;
inline constexpr float MetrePixels = 10.0F;

enum Event : std::uint16_t {
    NoEvent = 0,
    Pinged  = 1U << 0U,
    Bumped  = 1U << 1U,
    Bitten  = 1U << 2U,
    Air     = 1U << 3U,
    Pearl   = 1U << 4U,
    // Something heard the sonar.
    Woken  = 1U << 5U,
    LowAir = 1U << 6U,
};

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct Ping {
    Vector from;
    // Negative when there is none.
    float age = -1.0F;
};

enum class Kind : std::uint8_t { Nothing, Bubble, Pearl, Fish };

struct Thing {
    Kind kind = Kind::Nothing;
    Vector place;
    // Only the fish: where it is going, and for how long.
    Vector goal;
    float awake = 0.0F;
    // It has bitten, and goes away.
    float full = 0.0F;
    bool left  = false;
};

class Rules {
public:
    static constexpr std::size_t PingCount     = 3;
    static constexpr std::size_t ThingsInLayer = 4;
    static constexpr std::size_t LayerCount    = 7;
    static constexpr std::size_t ThingCount    = ThingsInLayer * LayerCount;

    void start(std::uint32_t seed);
    // Tilt from -1 to 1.
    std::uint16_t step(Vector tilt, bool ping, float seconds);

    // The two walls at this height. The cave has no end.
    float leftWall(float y) const;
    float rightWall(float y) const;
    // How much the sonar shows of this place now, from 0 to 1.
    float shown(const Vector& place) const;

    const Vector& place() const
    {
        return _place;
    }
    const Vector& speed() const
    {
        return _speed;
    }
    const std::array<Ping, PingCount>& pings() const
    {
        return _pings;
    }
    const std::array<Thing, ThingCount>& things() const
    {
        return _things;
    }
    float air() const
    {
        return _air;
    }
    // From 0 to 1, ready.
    float pingReady() const;
    // Cannot be bitten again at once.
    bool hurt() const
    {
        return _hurt > 0.0F;
    }
    // The thing that was just taken, or that has bitten.
    const Vector& lastPlace() const
    {
        return _last;
    }
    int metres() const;
    int pearls() const
    {
        return _pearls;
    }
    int score() const
    {
        return metres() + _pearls * PearlPoints;
    }
    bool over() const
    {
        return _air <= 0.0F;
    }

private:
    // Always the same for the same numbers, from 0 to 1.
    float noise(std::uint32_t kind, std::int32_t index) const;
    float wave(std::uint32_t kind, float y, float length) const;
    float middle(float y) const;
    float half(float y) const;
    void fill(std::int32_t layer);
    void moveFish(Thing& fish, float seconds);
    bool keepInside(Vector& place, float radius) const;

    std::uint32_t _seed = 1;
    Vector _place;
    Vector _speed;
    std::array<Ping, PingCount> _pings{};
    std::array<Thing, ThingCount> _things{};
    std::array<std::int32_t, LayerCount> _layers{};
    Vector _last;
    float _air       = MostAir;
    float _deepest   = 0.0F;
    float _wait      = 0.0F;
    float _hurt      = 0.0F;
    float _bump_wait = 0.0F;
    float _time      = 0.0F;
    int _pearls      = 0;
    bool _low        = false;
};

}  // namespace deep_dive
