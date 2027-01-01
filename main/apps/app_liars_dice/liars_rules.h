/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

// Dice under two cups. The players take turns to say how many dice of a face there are in all, always more, until one
// does not believe it. Ones count as any face. The dice come from the same seed on both devices: nothing has to be told
// at the end, and nobody can change them. No dependency on the hardware.
namespace liars_dice {

inline constexpr int FirstDice   = 5;
inline constexpr int PointsToWin = 3;
// A one is every face: nobody says it.
inline constexpr int FirstFace = 2;
inline constexpr int LastFace  = 6;

struct Bid {
    int count = 0;
    int face  = 0;

    bool operator==(const Bid& other) const
    {
        return count == other.count && face == other.face;
    }
    // More dice, or as many of a higher face.
    bool above(const Bid& other) const
    {
        return count > other.count || (count == other.count && face > other.face);
    }
};

enum class Phase : std::uint8_t {
    Bidding,
    // Somebody said liar: all the dice are seen.
    Shown,
    Over,
};

enum Event : std::uint8_t {
    IBid     = 1U << 0U,
    TheyBid  = 1U << 1U,
    ICall    = 1U << 2U,
    TheyCall = 1U << 3U,
    NewHand  = 1U << 4U,
    Ended    = 1U << 5U,
};

using Bytes = std::vector<std::uint8_t>;

class Rules {
public:
    void start(std::uint32_t seed, bool host, bool first);

    bool myTurn() const
    {
        return _phase == Phase::Bidding && _my_turn;
    }
    bool allowed(const Bid& bid) const;
    // The least that can be said now. Empty when nothing is above the last one.
    std::optional<Bid> least() const;
    // The lowest allowed one with this face.
    std::optional<Bid> leastOf(int face) const;
    std::uint8_t bid(const Bid& bid);
    bool canCall() const
    {
        return myTurn() && _last.count > 0;
    }
    std::uint8_t call();
    // After the dice were seen. The same on both, each one in its own time.
    std::uint8_t next();

    // For the other device. What must arrive, once and in order.
    std::optional<Bytes> takeNews();
    std::uint8_t receive(const Bytes& news);

    Phase phase() const
    {
        return _phase;
    }
    int hand() const
    {
        return _hand;
    }
    // Only the first ones are in the game.
    const std::array<int, FirstDice>& mine() const
    {
        return _dice[0];
    }
    const std::array<int, FirstDice>& their() const
    {
        return _dice[1];
    }
    int myDice() const
    {
        return FirstDice - _their_points;
    }
    int theirDice() const
    {
        return FirstDice - _points;
    }
    int dice() const
    {
        return myDice() + theirDice();
    }
    // No dice when nobody has said anything.
    const Bid& last() const
    {
        return _last;
    }
    // Who said the last one.
    bool lastIsMine() const
    {
        return _last_mine;
    }
    // Of all the dice, with the ones.
    int countOf(int face) const;
    // In Shown: whether what was said was true, and who won the hand.
    bool wasTrue() const
    {
        return countOf(_last.face) >= _last.count;
    }
    bool iCalled() const
    {
        return !_last_mine;
    }
    bool handWon() const
    {
        return _hand_won;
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
    void roll();
    void show();

    std::array<std::array<int, FirstDice>, 2> _dice{};
    std::optional<Bytes> _news;
    std::uint32_t _seed = 1;
    Bid _last;
    Phase _phase      = Phase::Over;
    bool _host        = true;
    bool _my_turn     = true;
    bool _last_mine   = false;
    bool _hand_won    = false;
    int _hand         = 0;
    int _points       = 0;
    int _their_points = 0;
};

}  // namespace liars_dice
