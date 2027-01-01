/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "liars_rules.h"

#include <utility>

namespace liars_dice {

namespace {

// The kinds of news.
constexpr std::uint8_t BidNews  = 1;
constexpr std::uint8_t CallNews = 2;

// Six faces equally likely: the seeds of two hands are close to each other, so they are mixed well.
int faceOf(std::uint32_t& state)
{
    while (true) {
        state += 0x9E3779B9U;
        std::uint32_t value = state;
        value               = (value ^ value >> 16U) * 0x85EBCA6BU;
        value               = (value ^ value >> 13U) * 0xC2B2AE35U;
        value ^= value >> 16U;
        if (value < 4294967292U) {
            return static_cast<int>(value % 6U) + 1;
        }
    }
}

}  // namespace

void Rules::start(std::uint32_t seed, bool host, bool first)
{
    *this    = Rules{};
    _seed    = seed;
    _host    = host;
    _my_turn = first;
    roll();
}

void Rules::roll()
{
    ++_hand;
    _phase              = Phase::Bidding;
    _last               = {};
    std::uint32_t state = _seed ^ static_cast<std::uint32_t>(_hand) * 0x27D4EB2FU;
    // The host first, on both.
    for (const std::size_t side : {std::size_t{0}, std::size_t{1}}) {
        for (auto& die : _dice[_host ? side : 1 - side]) {
            die = faceOf(state);
        }
    }
}

int Rules::countOf(int face) const
{
    int count = 0;
    for (int side = 0; side < 2; ++side) {
        for (int index = 0; index < (side == 0 ? myDice() : theirDice()); ++index) {
            // In the dice of this hand: the points of it are added when the next one begins.
            const int die = _dice[static_cast<std::size_t>(side)][static_cast<std::size_t>(index)];
            count += die == face || die == 1 ? 1 : 0;
        }
    }
    return count;
}

bool Rules::allowed(const Bid& bid) const
{
    return bid.count >= 1 && bid.count <= dice() && bid.face >= FirstFace && bid.face <= LastFace && bid.above(_last);
}

std::optional<Bid> Rules::leastOf(int face) const
{
    for (int count = _last.count > 0 ? _last.count : 1; count <= dice(); ++count) {
        if (allowed({count, face})) {
            return Bid{count, face};
        }
    }
    return std::nullopt;
}

std::optional<Bid> Rules::least() const
{
    std::optional<Bid> best;
    for (int face = FirstFace; face <= LastFace; ++face) {
        if (const auto bid = leastOf(face); bid && (!best || best->above(*bid))) {
            best = bid;
        }
    }
    return best;
}

std::uint8_t Rules::bid(const Bid& bid)
{
    if (!myTurn() || !allowed(bid)) {
        return 0;
    }
    _last      = bid;
    _last_mine = true;
    _my_turn   = false;
    _news      = Bytes{BidNews, static_cast<std::uint8_t>(_hand), static_cast<std::uint8_t>(bid.count),
                  static_cast<std::uint8_t>(bid.face)};
    return IBid;
}

void Rules::show()
{
    _phase    = Phase::Shown;
    _hand_won = wasTrue() == _last_mine;
}

std::uint8_t Rules::call()
{
    if (!canCall()) {
        return 0;
    }
    _news = Bytes{CallNews, static_cast<std::uint8_t>(_hand)};
    show();
    return ICall;
}

std::uint8_t Rules::next()
{
    if (_phase != Phase::Shown) {
        return 0;
    }
    ++(_hand_won ? _points : _their_points);
    if (_points >= PointsToWin || _their_points >= PointsToWin) {
        _phase = Phase::Over;
        return Ended;
    }
    // Who lost begins.
    _my_turn = !_hand_won;
    roll();
    return NewHand;
}

std::optional<Bytes> Rules::takeNews()
{
    return std::exchange(_news, std::nullopt);
}

std::uint8_t Rules::receive(const Bytes& news)
{
    if (news.size() < 2) {
        return 0;
    }
    std::uint8_t events = 0;
    if (_phase == Phase::Shown && news[1] == static_cast<std::uint8_t>(_hand + 1)) {
        // The other one has looked at the dice for less time.
        events |= next();
    }
    if (_phase != Phase::Bidding || _my_turn || news[1] != static_cast<std::uint8_t>(_hand)) {
        return events;
    }
    if (news[0] == BidNews && news.size() == 4) {
        const Bid bid = {news[2], news[3]};
        if (!allowed(bid)) {
            return events;
        }
        _last      = bid;
        _last_mine = false;
        _my_turn   = true;
        return events | TheyBid;
    }
    if (news[0] == CallNews && news.size() == 2 && _last.count > 0) {
        show();
        return events | TheyCall;
    }
    return events;
}

}  // namespace liars_dice
