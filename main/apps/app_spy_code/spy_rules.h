/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

// Each one hides a code of four numbers, then both try to open the safe of the other at the same time: nobody waits
// for a turn. After each try the safe tells how many numbers are right, and how many are right in another place. Who
// needs fewer tries wins, and with the same number who was quicker. Every try travels with its time, so that both
// devices reach the same result whatever the radio does. No dependency on the hardware.
namespace spy_code {

inline constexpr std::size_t Places    = 4;
inline constexpr std::size_t MostTries = 8;
// From 1 to this.
inline constexpr int Numbers       = 6;
inline constexpr float HideSeconds = 45.0F;
inline constexpr float TrySeconds  = 60.0F;

using Code  = std::array<std::uint8_t, Places>;
using Bytes = std::vector<std::uint8_t>;

struct Answer {
    int right     = 0;
    int elsewhere = 0;

    bool open() const
    {
        return right == static_cast<int>(Places);
    }
};

Answer compare(const Code& secret, const Code& guess);

struct Try {
    Code code{};
    Answer answer;
};

enum class Phase : std::uint8_t {
    Hiding,
    // The own code is hidden, theirs is not.
    Waiting,
    Trying,
    // Nothing more to try: the other one may still do it.
    Done,
    // Both codes are seen.
    Shown,
    Over,
};

enum class End : std::uint8_t {
    None,
    Won,
    Lost,
    // Nobody opened, or in the same time.
    Draw,
};

enum Event : std::uint8_t {
    Hidden     = 1U << 0U,
    Begun      = 1U << 1U,
    Tried      = 1U << 2U,
    IOpened    = 1U << 3U,
    TheyTried  = 1U << 4U,
    TheyOpened = 1U << 5U,
    Finished   = 1U << 6U,
};

// One side: how it is trying to open the safe of the other.
struct Side {
    std::array<Try, MostTries> tries{};
    std::size_t count = 0;
    // Tenths of a second for all the tries.
    std::uint32_t time = 0;

    bool opened() const
    {
        return count > 0 && tries[count - 1].answer.open();
    }
};

class Rules {
public:
    void start();

    // Hides the own code, or tries one on the safe of the other.
    std::uint8_t enter(const Code& code);
    // What is on the dial is taken when the time ends.
    std::uint8_t step(const Code& dial, float seconds);
    // After both codes were seen.
    void finish();

    // For the other device. What must arrive, once and in order.
    std::optional<Bytes> takeNews();
    std::uint8_t receive(const Bytes& news);

    Phase phase() const
    {
        return _phase;
    }
    const Code& secret() const
    {
        return _secret;
    }
    // To be shown only at the end.
    const Code& theirSecret() const
    {
        return _their_secret;
    }
    const Side& mine() const
    {
        return _mine;
    }
    const Side& their() const
    {
        return _their;
    }
    // Tries that can still be of use: after the other one has opened, no more than it needed.
    std::size_t triesLeft() const
    {
        return left(_mine, _their);
    }
    // From 1 to 0, of the time for this.
    float timeLeft() const;
    End end() const;

private:
    static std::size_t left(const Side& side, const Side& other);
    std::uint8_t settle();

    Code _secret{};
    Code _their_secret{};
    bool _their_hidden = false;
    Side _mine;
    Side _their;
    Phase _phase = Phase::Over;
    float _clock = 0.0F;
    std::deque<Bytes> _news;
};

}  // namespace spy_code
