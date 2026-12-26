/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <optional>

// Opening safes by turning their dial. Angles are degrees, positive clockwise. No dependency on the device.
namespace safe_cracker {

inline constexpr int DialNumbers        = 60;
inline constexpr float DegreesPerNumber = 360.0F / static_cast<float>(DialNumbers);
inline constexpr int NumbersPerSafe     = 3;
inline constexpr float GameSeconds      = 150.0F;

enum class Phase : std::uint8_t {
    Dialing,
    Opening,
    // Between two safes the player turns the device back.
    TurningBack,
    Over,
};

// More than one can happen in a step.
enum Event : std::uint8_t {
    NoEvent  = 0,
    Tick     = 1U << 0U,
    Found    = 1U << 1U,
    Wrong    = 1U << 2U,
    Opened   = 1U << 3U,
    NewSafe  = 1U << 4U,
    Caught   = 1U << 5U,
    TimeOver = 1U << 6U,
};

class Rules {
public:
    // The seed decides the numbers.
    void start(std::uint32_t seed, float angle);
    // Speed in degrees per second, and the angle where the player pressed, if so. Returns the events.
    std::uint8_t step(float angle, float speed, std::optional<float> tried, float seconds);

    Phase phase() const
    {
        return _phase;
    }
    // Direction to turn: 1 clockwise, -1 counterclockwise.
    int direction() const;
    // From 0 to 1 at the last click, higher near the number. 0 when turning the other way.
    float closeness() const
    {
        return _closeness;
    }
    // The last click was on the number.
    bool onNumber() const
    {
        return _on_number;
    }
    // From 0 to 1, then the player is caught.
    float alarm() const
    {
        return _alarm;
    }
    bool tooFast() const
    {
        return _too_fast;
    }
    float secondsLeft() const
    {
        return _seconds_left;
    }
    int found() const
    {
        return _found;
    }
    // From 1.
    int safe() const
    {
        return _safe;
    }
    int opened() const
    {
        return _opened;
    }
    int score() const
    {
        return _score;
    }
    // Points of the last safe.
    int reward() const
    {
        return _reward;
    }
    // From 0 to 1.
    float openingProgress() const;
    // Number under the mark for an angle of the device.
    static int numberAt(float angle);
    // For the tests: angle of the number to find, and how far from it is still good.
    float target() const;
    float tolerance() const;
    float speedLimit() const;

private:
    void newSafe(float angle);
    int random(int from, int to);

    std::uint32_t _random = 1;
    Phase _phase          = Phase::Over;
    int _safe             = 1;
    int _found            = 0;
    int _score            = 0;
    int _reward           = 0;
    int _opened           = 0;
    // In numbers of the dial from the start position, positive clockwise.
    std::array<int, NumbersPerSafe> _targets{};
    std::array<int, NumbersPerSafe> _directions{};
    // Whole turns are ignored when turning back.
    float _origin        = 0.0F;
    int _last_click      = 0;
    float _closeness     = 0.0F;
    bool _on_number      = false;
    float _alarm         = 0.0F;
    bool _too_fast       = false;
    float _seconds_left  = 0.0F;
    float _phase_seconds = 0.0F;
};

}  // namespace safe_cracker
