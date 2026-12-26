/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstdint>

// Boats that come to the rocks around a lighthouse, and a light that turns with the device.
// Angles are degrees clockwise from the top, distances are pixels from the lighthouse. No dependency on the device.
namespace lighthouse {

inline constexpr float SeaRadius   = 112.0F;
inline constexpr float RocksRadius = 38.0F;
// The land is behind: boats come only within this angle from the top.
inline constexpr float SeaDegrees  = 100.0F;
inline constexpr float GameSeconds = 120.0F;
inline constexpr int Lives         = 3;
inline constexpr int SailPoints    = 10;
inline constexpr int SteamerPoints = 20;
// More for a boat stopped far from the rocks.
inline constexpr int FarPoints = 10;

struct Beam {
    // Half of its width.
    float degrees = 0.0F;
    float reach   = 0.0F;
    // Seconds to light a sailing boat.
    float seconds = 0.0F;
};

inline constexpr Beam Narrow = {9.0F, SeaRadius, 0.45F};
inline constexpr Beam Wide   = {30.0F, 74.0F, 0.8F};

enum class BoatState : std::uint8_t {
    None,
    Coming,
    // It has seen the light.
    Leaving,
    Sinking,
};

struct Boat {
    BoatState state = BoatState::None;
    // Slower, and needs twice the light.
    bool steamer   = false;
    float angle    = 0.0F;
    float distance = 0.0F;
    // Degrees and pixels per second.
    float drift = 0.0F;
    float speed = 0.0F;
    // From 0 to 1.
    float light = 0.0F;
    bool lit    = false;
    // In this state.
    float seconds = 0.0F;
};

// More than one can happen in a step.
enum Event : std::uint8_t {
    NoEvent        = 0,
    SteamerAppears = 1U << 0U,
    Saved          = 1U << 1U,
    Wrecked        = 1U << 2U,
};

class Rules {
public:
    static constexpr std::size_t BoatCount = 10;
    static constexpr float SinkSeconds     = 0.9F;

    void start(std::uint32_t seed);
    void toggleBeam()
    {
        _wide = !_wide;
    }
    // Angle of the device in degrees, positive clockwise. Returns the events.
    std::uint8_t step(float angle, float seconds);

    const Beam& beam() const
    {
        return _wide ? Wide : Narrow;
    }
    bool wide() const
    {
        return _wide;
    }
    const std::array<Boat, BoatCount>& boats() const
    {
        return _boats;
    }
    // Of the last event.
    const Boat& lastBoat() const
    {
        return _boats[_last_boat];
    }
    bool over() const
    {
        return _over;
    }
    int lives() const
    {
        return _lives;
    }
    int saved() const
    {
        return _saved;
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
    // From 0 to 1 during the game.
    float difficulty() const;
    std::uint8_t launchBoats();
    bool launch(const Boat& boat);
    std::uint8_t sail(Boat& boat, float angle, float seconds);

    motion_game::Random _random;
    std::array<Boat, BoatCount> _boats{};
    std::size_t _last_boat = 0;
    bool _wide             = false;
    bool _over             = true;
    int _lives             = 0;
    int _saved             = 0;
    int _launched          = 0;
    int _score             = 0;
    float _next_boat       = 0.0F;
    float _seconds_left    = 0.0F;
};

}  // namespace lighthouse
