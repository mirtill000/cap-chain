/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "visit_rules.h"

#include <utility>

namespace pet_visit {

namespace {

constexpr int FriendsFun         = 3;
constexpr std::size_t LongestPet = 128;

bool isEgg(const pet::Pet& pet)
{
    return pet.stage() == pet::Stage::Egg;
}

}  // namespace

void Visit::start(const pet::Pet& own)
{
    *this = Visit{};
    _own  = own;
}

void Visit::tell(Kind kind, const std::string& text)
{
    Message message = {static_cast<std::uint8_t>(kind)};
    message.insert(message.end(), text.begin(), text.end());
    _outgoing.push_back(std::move(message));
}

Result Visit::send()
{
    if (_away) {
        return Result::Nobody;
    }
    if (isEgg(_own)) {
        return Result::StillAnEgg;
    }
    if (_own.asleep()) {
        return Result::Refused;
    }
    _away = true;
    tell(Kind::Arrives, _own.save());
    return Result::Done;
}

Result Visit::call()
{
    if (!_away) {
        return Result::Nobody;
    }
    _away = false;
    tell(Kind::Leaves);
    return Result::Done;
}

Result Visit::treat()
{
    const bool home = !_away && !isEgg(_own);
    if (!home && !_guest) {
        return !_away ? Result::StillAnEgg : Result::Nobody;
    }
    bool eaten = false;
    if (_guest && _guest->feed() == pet::Reply::Done) {
        tell(Kind::Treat);
        eaten = true;
    }
    if (home && _own.feed() == pet::Reply::Done) {
        _changed = true;
        eaten    = true;
    }
    return eaten ? Result::Done : Result::Refused;
}

Result Visit::ball()
{
    const bool home = !_away && !isEgg(_own);
    if (!home && !_guest) {
        return !_away ? Result::StillAnEgg : Result::Nobody;
    }
    const bool together = home && _guest;
    bool played         = false;
    if (_guest && _guest->play() == pet::Reply::Done) {
        if (together) {
            _guest->enjoy(FriendsFun);
        }
        tell(together ? Kind::BallTogether : Kind::Ball);
        played = true;
    }
    if (home && _own.play() == pet::Reply::Done) {
        if (together) {
            _own.enjoy(FriendsFun);
        }
        _changed = true;
        played   = true;
    }
    return played ? Result::Done : Result::Refused;
}

std::uint8_t Visit::receive(const Message& message)
{
    if (message.empty()) {
        return 0;
    }
    switch (static_cast<Kind>(message.front())) {
        case Kind::Arrives: {
            if (message.size() > LongestPet) {
                return 0;
            }
            pet::Pet guest;
            guest.load(std::string(message.begin() + 1, message.end()));
            if (isEgg(guest)) {
                return 0;
            }
            _guest = guest;
            return GuestCame;
        }
        case Kind::Leaves:
            return std::exchange(_guest, std::nullopt) ? GuestLeft : 0;
        // Only while it is away: who is at home is not in the hands of the other one.
        case Kind::Treat:
            if (_away && _own.feed() == pet::Reply::Done) {
                _changed = true;
                return GotTreat;
            }
            return 0;
        case Kind::Ball:
        case Kind::BallTogether:
            if (_away && _own.play() == pet::Reply::Done) {
                if (static_cast<Kind>(message.front()) == Kind::BallTogether) {
                    _own.enjoy(FriendsFun);
                }
                _changed = true;
                return GotBall;
            }
            return 0;
        default:
            return 0;
    }
}

void Visit::alone()
{
    _away = false;
    _guest.reset();
    _outgoing.clear();
}

std::optional<Message> Visit::takeMessage()
{
    if (_outgoing.empty()) {
        return std::nullopt;
    }
    Message message = std::move(_outgoing.front());
    _outgoing.erase(_outgoing.begin());
    return message;
}

bool Visit::takeChanged()
{
    return std::exchange(_changed, false);
}

}  // namespace pet_visit
