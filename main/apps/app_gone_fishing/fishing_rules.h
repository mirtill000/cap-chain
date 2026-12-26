/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "fish.h"

#include <apps/common/motion_game/random.h>
#include <cstddef>
#include <cstdint>

// Casting, waiting, hooking and reeling in. No dependency on the display or on the hardware.
namespace gone_fishing {

inline constexpr float GameSeconds   = 140.0F;
inline constexpr float CastSeconds   = 0.9F;
inline constexpr float CaughtSeconds = 2.6F;
inline constexpr float LostSeconds   = 1.5F;
inline constexpr float NearestCast   = 7.0F;
inline constexpr float FarthestCast  = 24.0F;
// The line has no more than this.
inline constexpr float LongestLine = 30.0F;

enum class Phase : std::uint8_t {
    Ready,
    Casting,
    Waiting,
    Bite,
    Reeling,
    Caught,
    Lost,
    Over,
};

enum class Loss : std::uint8_t {
    TooEarly,
    TooLate,
    Broken,
    // It took all the line.
    Away,
};

enum Event : std::uint8_t {
    NoEvent   = 0,
    Cast      = 1 << 0,
    Splash    = 1 << 1,
    Nibble    = 1 << 2,
    Bitten    = 1 << 3,
    Hooked    = 1 << 4,
    PullStart = 1 << 5,
    Landed    = 1 << 6,
    Escaped   = 1 << 7,
};

struct Input {
    // A flick of the wrist, in degrees per second. 0 for none.
    float flick = 0.0F;
    bool reel   = false;
};

class Rules {
public:
    void start(std::uint32_t seed);
    std::uint8_t step(const Input& input, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    float phaseSeconds() const
    {
        return _phase_seconds;
    }
    Loss loss() const
    {
        return _loss;
    }
    // Meters from the pier.
    float distance() const
    {
        return _distance;
    }
    // From 0 to 1, when the line breaks.
    float tension() const
    {
        return _tension;
    }
    // The fish swims away: better not to reel.
    bool pulling() const
    {
        return _phase == Phase::Reeling && _pulling;
    }
    // On the line, or just caught.
    std::size_t fish() const
    {
        return _fish;
    }
    // Centimeters.
    int size() const
    {
        return _size;
    }
    int lastPoints() const
    {
        return _last_points;
    }
    int caught() const
    {
        return _caught;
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
    std::uint8_t lose(Loss loss);
    void chooseFish();
    std::uint8_t wait(const Input& input, float seconds);
    std::uint8_t reel(bool reeling, float seconds);

    motion_game::Random _random;
    Phase _phase         = Phase::Ready;
    Loss _loss           = Loss::TooEarly;
    float _phase_seconds = 0.0F;
    float _distance      = 0.0F;
    // From 0 near to 1 far away.
    float _place        = 0.0F;
    float _until_bite   = 0.0F;
    float _until_nibble = 0.0F;
    float _bite_seconds = 0.0F;
    float _tension      = 0.0F;
    float _until_change = 0.0F;
    float _seconds_left = GameSeconds;
    std::size_t _fish   = 0;
    int _size           = 0;
    int _last_points    = 0;
    int _caught         = 0;
    int _score          = 0;
    bool _pulling       = false;
};

}  // namespace gone_fishing
