/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "duel_rules.h"

#include <algorithm>
#include <utility>

namespace duel {

namespace {

constexpr float ShortestWaitMs   = 1800.0F;
constexpr float LongestWaitMs    = 5500.0F;
constexpr float DecoyChance      = 0.5F;
constexpr std::uint32_t DecoyMs  = 550;
constexpr std::uint32_t ResultMs = 2600;

bool isTime(std::uint16_t value)
{
    return value < NoPress;
}

}  // namespace

void Rules::start(std::uint32_t seed, std::uint32_t now)
{
    *this   = Rules{};
    _random = motion_game::Random(seed);
    nextDraw(now);
}

void Rules::nextDraw(std::uint32_t now)
{
    ++_draw;
    _phase = Phase::Waiting;
    _since = now;
    _wait  = static_cast<std::uint32_t>(_random.between(ShortestWaitMs, LongestWaitMs));
    // Always the same numbers taken, on both devices.
    const bool decoy = _random.part() < DecoyChance;
    const float at   = _random.between(0.35F, 0.75F);
    _decoy_at        = decoy ? static_cast<std::uint32_t>(static_cast<float>(_wait) * at) : 0;
    _decoy_told      = false;
    _signal_shown    = false;
    _mine.reset();
    _theirs.reset();
    _winner = 0;
    if (_early && _early->draw == _draw) {
        receive(*std::exchange(_early, std::nullopt));
    }
}

bool Rules::decoy(std::uint32_t now) const
{
    const std::uint32_t passed = now - _since;
    return _phase == Phase::Waiting && _decoy_at > 0 && passed >= _decoy_at && passed < _decoy_at + DecoyMs;
}

void Rules::finish(std::uint16_t value)
{
    _mine     = value;
    _outgoing = Shot{_draw, value};
    _phase    = Phase::Done;
}

std::uint8_t Rules::update(std::uint32_t now)
{
    std::uint8_t events = 0;
    if (_phase == Phase::Waiting) {
        if (decoy(now) && !_decoy_told) {
            _decoy_told = true;
            events |= Decoy;
        }
        if (now - _since >= _wait) {
            _phase     = Phase::Signal;
            _signal_at = now;
            events |= Fire;
        }
    } else if (_phase == Phase::Signal &&
               static_cast<std::int32_t>(now - _signal_at) >= static_cast<std::int32_t>(LongestMs)) {
        finish(NoPress);
    } else if (_phase == Phase::Result && now - _since >= ResultMs) {
        if (_points >= PointsToWin || _their_points >= PointsToWin) {
            _phase = Phase::Over;
            return Ended;
        }
        nextDraw(now);
    }
    if (_theirs == TooEarly && !_mine) {
        // Already decided: nothing more to press.
        finish(NoPress);
    }
    if (_phase == Phase::Done && _mine && _theirs) {
        events |= settle(now);
    }
    return events;
}

void Rules::shown(std::uint32_t now)
{
    if (_phase == Phase::Signal && !_signal_shown) {
        _signal_shown = true;
        _signal_at    = now;
    }
}

void Rules::press(std::uint32_t at)
{
    if (_phase == Phase::Waiting) {
        finish(TooEarly);
    } else if (_phase == Phase::Signal) {
        const auto passed = static_cast<std::int32_t>(at - _signal_at);
        // Down before the signal was on the display.
        finish(!_signal_shown || passed <= 0
                   ? TooEarly
                   : static_cast<std::uint16_t>(std::min<std::int32_t>(passed, static_cast<std::int32_t>(LongestMs))));
    }
}

void Rules::receive(const Shot& shot)
{
    if (shot.draw == _draw && _phase != Phase::Result && _phase != Phase::Over) {
        _theirs = shot.value;
    } else if (shot.draw == static_cast<std::uint8_t>(_draw + 1)) {
        _early = shot;
    }
}

std::optional<Shot> Rules::takeShot()
{
    return std::exchange(_outgoing, std::nullopt);
}

std::uint8_t Rules::settle(std::uint32_t now)
{
    // The smaller time wins, any time wins against none, and none wins against a press that was too early.
    const std::uint16_t first  = *_mine;
    const std::uint16_t second = *_theirs;
    _winner                    = 0;
    if (first != second && (isTime(first) || isTime(second) || first == TooEarly || second == TooEarly)) {
        _winner = first < second ? 1 : -1;
    }
    _points += _winner > 0 ? 1 : 0;
    _their_points += _winner < 0 ? 1 : 0;
    _phase = Phase::Result;
    _since = now;
    return Settled;
}

}  // namespace duel
