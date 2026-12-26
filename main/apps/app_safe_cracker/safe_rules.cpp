/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "safe_rules.h"

#include <algorithm>
#include <cmath>

namespace {

// Farthest numbers, still easy for the wrists: 108 degrees.
constexpr int Reach = 18;
// At least this many numbers from the one before.
constexpr int NearestFirst    = 6;
constexpr int NearestNext     = 7;
constexpr int FarthestNext    = 22;
constexpr float ClickOverlap  = 0.6F;
constexpr float AlarmRise     = 1.1F;
constexpr float AlarmFall     = 0.05F;
constexpr float WrongAlarm    = 0.3F;
constexpr float OpeningTime   = 1.4F;
constexpr float BackDegrees   = 12.0F;
constexpr int PointsPerSafe   = 100;
constexpr float QuietPoints   = 100.0F;
constexpr float LargestExcess = 1.5F;

}  // namespace

namespace safe_cracker {

int Rules::random(int from, int to)
{
    _random ^= _random << 13U;
    _random ^= _random >> 17U;
    _random ^= _random << 5U;
    return from + static_cast<int>((_random >> 8U) % static_cast<std::uint32_t>(to - from + 1));
}

void Rules::start(std::uint32_t seed, float angle)
{
    _random       = seed == 0 ? 1 : seed;
    _safe         = 1;
    _score        = 0;
    _reward       = 0;
    _opened       = 0;
    _alarm        = 0.0F;
    _too_fast     = false;
    _seconds_left = GameSeconds;
    newSafe(angle);
}

void Rules::newSafe(float angle)
{
    _phase         = Phase::Dialing;
    _phase_seconds = 0.0F;
    _found         = 0;
    _closeness     = 0.0F;
    _on_number     = false;
    _origin        = 360.0F * std::round(angle / 360.0F);
    _last_click    = static_cast<int>(std::lround(angle / DegreesPerNumber));

    int direction = random(0, 1) == 0 ? -1 : 1;
    int position  = 0;
    for (int index = 0; index < NumbersPerSafe; ++index) {
        const int room    = Reach - direction * position;
        const int nearest = index == 0 ? NearestFirst : NearestNext;
        position += direction * random(nearest, std::min(room, FarthestNext));
        _targets[index]    = position;
        _directions[index] = direction;
        direction          = -direction;
    }
}

int Rules::direction() const
{
    if (_phase == Phase::TurningBack) {
        return _last_click * DegreesPerNumber > _origin ? -1 : 1;
    }
    return _directions[std::min(_found, NumbersPerSafe - 1)];
}

float Rules::target() const
{
    return _origin + static_cast<float>(_targets[std::min(_found, NumbersPerSafe - 1)]) * DegreesPerNumber;
}

// A little over one number at first, then the exact one.
float Rules::tolerance() const
{
    return std::max(4.5F, 9.0F - 0.75F * static_cast<float>(_safe - 1));
}

float Rules::speedLimit() const
{
    return std::max(50.0F, 100.0F - 7.0F * static_cast<float>(_safe - 1));
}

float Rules::openingProgress() const
{
    return _phase == Phase::Opening ? std::min(_phase_seconds / OpeningTime, 1.0F) : 0.0F;
}

int Rules::numberAt(float angle)
{
    const int number = static_cast<int>(std::lround(-angle / DegreesPerNumber)) % DialNumbers;
    return number < 0 ? number + DialNumbers : number;
}

std::uint8_t Rules::step(float angle, float speed, std::optional<float> tried, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _phase_seconds += seconds;

    const float position = angle / DegreesPerNumber;
    // A dial held between two numbers does not click again and again.
    const bool clicked = std::abs(position - static_cast<float>(_last_click)) > ClickOverlap;
    const int moved    = clicked && position < static_cast<float>(_last_click) ? -1 : 1;
    if (clicked) {
        _last_click = static_cast<int>(std::lround(position));
        events |= Tick;
    }

    if (_phase == Phase::Opening) {
        _too_fast = false;
        if (_phase_seconds >= OpeningTime) {
            _phase         = Phase::TurningBack;
            _phase_seconds = 0.0F;
        }
        return events;
    }

    _seconds_left -= seconds;
    if (_seconds_left <= 0.0F) {
        _seconds_left = 0.0F;
        _phase        = Phase::Over;
        return static_cast<std::uint8_t>(events | TimeOver);
    }

    if (_phase == Phase::TurningBack) {
        _too_fast  = false;
        _closeness = 0.0F;
        if (std::abs(std::remainder(angle, 360.0F)) <= BackDegrees) {
            ++_safe;
            _alarm *= 0.5F;
            newSafe(angle);
            events |= NewSafe;
        }
        return events;
    }

    if (clicked) {
        // The number is heard only in its direction.
        const bool heard  = moved == direction();
        const float range = std::max(36.0F, 66.0F - 5.0F * static_cast<float>(_safe - 1));
        const float click = std::abs(static_cast<float>(_last_click) * DegreesPerNumber - target());
        _closeness        = heard ? std::max(0.0F, 1.0F - click / range) : 0.0F;
        _on_number        = heard && click < DegreesPerNumber / 2.0F;
    }

    const float excess = std::abs(speed) / speedLimit() - 1.0F;
    _too_fast          = excess > 0.0F;
    if (_too_fast) {
        _alarm += AlarmRise * (0.25F + std::min(excess, LargestExcess)) * seconds;
    } else {
        _alarm = std::max(0.0F, _alarm - AlarmFall * seconds);
    }

    if (tried) {
        if (std::abs(*tried - target()) <= tolerance()) {
            ++_found;
            _closeness = 0.0F;
            _on_number = false;
            events |= Found;
            if (_found == NumbersPerSafe) {
                _reward = PointsPerSafe * _safe +
                          static_cast<int>(std::lround((1.0F - std::min(_alarm, 1.0F)) * QuietPoints));
                _score += _reward;
                ++_opened;
                _phase         = Phase::Opening;
                _phase_seconds = 0.0F;
                events |= Opened;
            }
        } else {
            _alarm += WrongAlarm;
            events |= Wrong;
        }
    }
    if (_alarm >= 1.0F) {
        _alarm = 1.0F;
        _phase = Phase::Over;
        events |= Caught;
    }
    return events;
}

}  // namespace safe_cracker
