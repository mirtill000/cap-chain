/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <cstdint>
#include <optional>

// Who presses first after the signal. Each device measures its own player, so that the radio takes nothing from
// anybody. No dependency on the hardware.
namespace duel {

inline constexpr int PointsToWin = 3;
// Instead of the milliseconds of a press.
inline constexpr std::uint16_t TooEarly  = 0xFFFE;
inline constexpr std::uint16_t NoPress   = 0xFFFD;
inline constexpr std::uint32_t LongestMs = 2500;

enum class Phase : std::uint8_t {
    // The signal comes after a time that nobody knows.
    Waiting,
    Signal,
    // This player is done, the other one not yet.
    Done,
    Result,
    Over,
};

enum Event : std::uint8_t {
    // Something appears that is not the signal.
    Decoy   = 1U << 0U,
    Fire    = 1U << 1U,
    Settled = 1U << 2U,
    Ended   = 1U << 3U,
};

struct Shot {
    std::uint8_t draw   = 0;
    std::uint16_t value = NoPress;
};

class Rules {
public:
    // The same seed on both.
    void start(std::uint32_t seed, std::uint32_t now);
    std::uint8_t update(std::uint32_t now);
    // The signal was drawn now: the time counts from here.
    void shown(std::uint32_t now);
    void press(std::uint32_t at);
    void receive(const Shot& shot);
    // What the other device has to know, once.
    std::optional<Shot> takeShot();

    Phase phase() const
    {
        return _phase;
    }
    bool decoy(std::uint32_t now) const;
    std::uint16_t mine() const
    {
        return _mine.value_or(NoPress);
    }
    std::uint16_t theirs() const
    {
        return _theirs.value_or(NoPress);
    }
    // 1 this player, -1 the other one, 0 nobody.
    int winner() const
    {
        return _winner;
    }
    int points() const
    {
        return _points;
    }
    int theirPoints() const
    {
        return _their_points;
    }
    int draw() const
    {
        return _draw;
    }

private:
    void nextDraw(std::uint32_t now);
    void finish(std::uint16_t value);
    std::uint8_t settle(std::uint32_t now);

    motion_game::Random _random;
    Phase _phase             = Phase::Over;
    std::uint8_t _draw       = 0;
    std::uint32_t _since     = 0;
    std::uint32_t _wait      = 0;
    std::uint32_t _decoy_at  = 0;
    bool _decoy_told         = false;
    std::uint32_t _signal_at = 0;
    bool _signal_shown       = false;
    std::optional<std::uint16_t> _mine;
    std::optional<std::uint16_t> _theirs;
    // Of the next draw: the other device may be a little ahead.
    std::optional<Shot> _early;
    std::optional<Shot> _outgoing;
    int _winner       = 0;
    int _points       = 0;
    int _their_points = 0;
};

}  // namespace duel
