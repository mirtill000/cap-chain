/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "fishing_rules.h"

#include <algorithm>
#include <cmath>

namespace {

// Degrees per second for the nearest and the farthest place.
constexpr float WeakFlick   = 260.0F;
constexpr float StrongFlick = 850.0F;

constexpr float ShortestWait = 1.6F;
constexpr float LongestWait  = 6.0F;
constexpr float SlowestBite  = 1.4F;
constexpr float FastestBite  = 0.8F;

constexpr float ReelSpeed = 6.0F;
constexpr float SwimSpeed = 2.4F;
// Where the tension goes, and how fast.
constexpr float CalmTension     = 0.45F;
constexpr float PullTension     = 1.1F;
constexpr float SlackTension    = 0.05F;
constexpr float RestingTension  = 0.4F;
constexpr float TensionResponse = 1.1F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

}  // namespace

namespace gone_fishing {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _loss         = Loss::TooEarly;
    _distance     = 0.0F;
    _tension      = 0.0F;
    _seconds_left = GameSeconds;
    _fish         = 0;
    _size         = 0;
    _last_points  = 0;
    _caught       = 0;
    _score        = 0;
    _pulling      = false;
    change(Phase::Ready);
}

void Rules::change(Phase phase)
{
    _phase         = phase;
    _phase_seconds = 0.0F;
}

std::uint8_t Rules::lose(Loss loss)
{
    _loss = loss;
    change(Phase::Lost);
    return Escaped;
}

void Rules::chooseFish()
{
    std::array<float, AllFish.size()> shares = {};
    float all                                = 0.0F;
    for (std::size_t index = 0; index < shares.size(); ++index) {
        // Fewer and fewer away from its place.
        const float away = std::abs(AllFish[index].place - _place) / 0.45F;
        shares[index]    = AllFish[index].share * std::max(0.0F, 1.0F - away);
        all += shares[index];
    }
    float chosen = _random.part() * all;
    _fish        = 0;
    for (std::size_t index = 0; index < shares.size(); ++index) {
        if (shares[index] > 0.0F) {
            _fish = index;
            if (chosen < shares[index]) {
                break;
            }
            chosen -= shares[index];
        }
    }
    // Large ones are rare.
    const float part = _random.part() * _random.part();
    const auto& fish = AllFish[_fish];
    _size = fish.smallest + static_cast<int>(std::lround(part * static_cast<float>(fish.largest - fish.smallest)));
}

std::uint8_t Rules::wait(const Input& input, float seconds)
{
    if (input.flick > 0.0F) {
        return lose(Loss::TooEarly);
    }
    _until_bite -= seconds;
    if (_until_bite <= 0.0F) {
        _bite_seconds = mix(SlowestBite, FastestBite, AllFish[_fish].strength);
        change(Phase::Bite);
        return Bitten;
    }
    _until_nibble -= seconds;
    if (_until_nibble <= 0.0F) {
        _until_nibble = _random.between(0.7F, 2.0F);
        // Not when it could be taken for a bite.
        return _until_bite > 0.6F ? Nibble : NoEvent;
    }
    return NoEvent;
}

std::uint8_t Rules::reel(bool reeling, float seconds)
{
    std::uint8_t events  = NoEvent;
    const float strength = AllFish[_fish].strength;
    _until_change -= seconds;
    if (_until_change <= 0.0F) {
        _pulling      = !_pulling;
        _until_change = _pulling ? _random.between(0.7F, 1.0F + strength) : _random.between(1.0F, 2.4F - strength);
        if (_pulling) {
            events |= PullStart;
        }
    }

    float goal = reeling ? CalmTension + 0.1F * strength : SlackTension;
    if (_pulling) {
        goal = reeling ? PullTension + 0.35F * strength : RestingTension * (0.5F + 0.5F * strength);
    }
    _tension += (goal - _tension) * std::min(1.0F, TensionResponse * seconds);
    if (_tension >= 1.0F) {
        _tension = 1.0F;
        return static_cast<std::uint8_t>(events | lose(Loss::Broken));
    }

    if (reeling) {
        _distance -= ReelSpeed * (_pulling ? 0.3F : 1.0F) * seconds;
    } else if (_pulling) {
        _distance += SwimSpeed * (0.4F + 0.6F * strength) * seconds;
    }
    if (_distance >= LongestLine) {
        return static_cast<std::uint8_t>(events | lose(Loss::Away));
    }
    if (_distance <= 0.0F) {
        const auto& fish = AllFish[_fish];
        const float part = static_cast<float>(_size - fish.smallest) / static_cast<float>(fish.largest - fish.smallest);
        _distance        = 0.0F;
        _last_points     = fish.points + static_cast<int>(std::lround(part * static_cast<float>(fish.points) * 0.5F));
        _score += _last_points;
        ++_caught;
        change(Phase::Caught);
        events |= Landed;
    }
    return events;
}

std::uint8_t Rules::step(const Input& input, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _phase_seconds += seconds;
    // The clock waits while a catch is shown.
    if (_phase != Phase::Caught) {
        _seconds_left = std::max(0.0F, _seconds_left - seconds);
    }
    // A fish on the line can still be brought in.
    if (_seconds_left <= 0.0F && _phase != Phase::Reeling && _phase != Phase::Caught && _phase != Phase::Bite) {
        change(Phase::Over);
        return NoEvent;
    }
    switch (_phase) {
        case Phase::Ready:
            if (input.flick > 0.0F) {
                _place    = std::clamp((input.flick - WeakFlick) / (StrongFlick - WeakFlick), 0.0F, 1.0F);
                _distance = mix(NearestCast, FarthestCast, _place);
                change(Phase::Casting);
                events |= Cast;
            }
            break;
        case Phase::Casting:
            if (_phase_seconds >= CastSeconds) {
                chooseFish();
                _until_bite   = _random.between(ShortestWait, LongestWait);
                _until_nibble = _random.between(0.7F, 2.0F);
                change(Phase::Waiting);
                events |= Splash;
            }
            break;
        case Phase::Waiting:
            events |= wait(input, seconds);
            break;
        case Phase::Bite:
            if (input.flick > 0.0F) {
                _tension      = 0.3F;
                _pulling      = false;
                _until_change = 1.0F;
                change(Phase::Reeling);
                events |= Hooked;
            } else if (_phase_seconds >= _bite_seconds) {
                events |= lose(Loss::TooLate);
            }
            break;
        case Phase::Reeling:
            events |= reel(input.reel, seconds);
            break;
        case Phase::Caught:
        case Phase::Lost:
            if (_phase_seconds >= (_phase == Phase::Caught ? CaughtSeconds : LostSeconds)) {
                _tension = 0.0F;
                change(Phase::Ready);
            }
            break;
        case Phase::Over:
            break;
    }
    return events;
}

}  // namespace gone_fishing
