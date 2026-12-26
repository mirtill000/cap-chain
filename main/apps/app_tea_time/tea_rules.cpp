/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tea_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

// Pixels per second squared at full tilt, and part of the speed lost each second.
constexpr float Push = 260.0F;
constexpr float Drag = 1.7F;
// Of the speed that remains after the border.
constexpr float Bounce = 0.3F;

// The tea: radians per second, damping, and how much the changes of speed move it. A steady push at full tilt leans it
// by about 1.3.
constexpr float Pace    = 8.8F;
constexpr float Damping = 0.18F;
constexpr float Lean    = 1.3F * Pace * Pace / Push;
// Slosh at which a full cup spills, and more for the empty part.
constexpr float FullRim  = 0.7F;
constexpr float EmptyRim = 0.9F;
// Tea lost each second for a slosh of 1 over the rim.
constexpr float SpillRate = 1.2F;
constexpr float LeastTea  = 0.05F;

constexpr int HardestCup       = 7;
constexpr float FirstHalfWidth = 46.0F;
constexpr float LastHalfWidth  = 34.0F;
constexpr int FirstPoints      = 42;
constexpr int MorePoints       = 5;
constexpr float FirstTurn      = 40.0F;
constexpr float LastTurn       = 75.0F;
// Of the direction, in a step of the path.
constexpr float SharpestStep = 11.0F;
// Easy to reach: then the cup goes to the middle by itself.
constexpr float ArrivalReach = 28.0F;

constexpr float ServedSeconds = 1.3F;
constexpr float EmptySeconds  = 1.3F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

}  // namespace

namespace tea_time {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _cups         = 0;
    _served       = 0;
    _last_points  = 0;
    _score        = 0;
    _seconds_left = GameSeconds;
    nextCup();
}

void Rules::change(Phase phase)
{
    _phase         = phase;
    _phase_seconds = 0.0F;
}

float Rules::rim() const
{
    return FullRim + EmptyRim * (1.0F - _tea);
}

void Rules::nextCup()
{
    layPath();
    ++_cups;
    _cup         = _path[0];
    _speed       = {};
    _slosh       = {};
    _slosh_speed = {};
    _nearest     = 0;
    _tea         = 1.0F;
    change(Phase::Carrying);
}

void Rules::layPath()
{
    const float hard = std::min(1.0F, static_cast<float>(_cups) / static_cast<float>(HardestCup));
    _half_width      = mix(FirstHalfWidth, LastHalfWidth, hard);
    _path_length     = std::min<std::size_t>(
        MaxPoints, static_cast<std::size_t>(FirstPoints + MorePoints * std::min(_cups, HardestCup)));

    // It always goes up, bending to one side and to the other.
    float side      = _random.part() < 0.5F ? -1.0F : 1.0F;
    float direction = 0.0F;
    float goal      = 0.0F;
    int until       = 4;
    _path[0]        = {};
    for (std::size_t index = 1; index < _path_length; ++index) {
        if (--until <= 0) {
            goal  = side * mix(FirstTurn, LastTurn, hard) * _random.between(0.6F, 1.0F);
            side  = -side;
            until = static_cast<int>(_random.between(9.0F, 16.0F));
        }
        direction += std::clamp(goal - direction, -SharpestStep, SharpestStep);
        _path[index] = {_path[index - 1].x + std::sin(direction * Radians) * PathStep,
                        _path[index - 1].y - std::cos(direction * Radians) * PathStep};
    }
}

// The border pushes the cup back. True for a bump.
bool Rules::keepOnPath()
{
    // Only near the last place: the path can come close to itself.
    const std::size_t first = _nearest > 4 ? _nearest - 4 : 0;
    const std::size_t last  = std::min(_path_length - 1, _nearest + 4);
    float best              = 1.0e9F;
    Vector closest;
    for (std::size_t index = first; index < last; ++index) {
        const Vector from = _path[index];
        const Vector to   = _path[index + 1];
        const Vector line = {to.x - from.x, to.y - from.y};
        const float part =
            std::clamp(((_cup.x - from.x) * line.x + (_cup.y - from.y) * line.y) / (PathStep * PathStep), 0.0F, 1.0F);
        const Vector place   = {from.x + line.x * part, from.y + line.y * part};
        const float distance = std::hypot(_cup.x - place.x, _cup.y - place.y);
        if (distance < best) {
            best     = distance;
            closest  = place;
            _nearest = part < 0.5F ? index : index + 1;
        }
    }
    const float room = _half_width - CupRadius;
    if (best <= room) {
        return false;
    }
    const Vector out = {(_cup.x - closest.x) / best, (_cup.y - closest.y) / best};
    _cup             = {closest.x + out.x * room, closest.y + out.y * room};
    const float hit  = _speed.x * out.x + _speed.y * out.y;
    if (hit <= 0.0F) {
        return false;
    }
    _speed.x -= out.x * hit * (1.0F + Bounce);
    _speed.y -= out.y * hit * (1.0F + Bounce);
    return hit > 20.0F;
}

std::uint8_t Rules::step(float tiltX, float tiltY, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    _phase_seconds += seconds;
    if (_phase == Phase::Served || _phase == Phase::Empty) {
        if (_phase == Phase::Served) {
            const Vector goal = _path[_path_length - 1];
            const float part  = std::min(1.0F, seconds * 10.0F);
            _cup.x += (goal.x - _cup.x) * part;
            _cup.y += (goal.y - _cup.y) * part;
        }
        // The clock waits.
        if (_phase_seconds < (_phase == Phase::Served ? ServedSeconds : EmptySeconds)) {
            return NoEvent;
        }
        nextCup();
        return NewCup;
    }

    std::uint8_t events = NoEvent;
    const Vector before = _speed;
    _speed.x += (tiltX * Push - _speed.x * Drag) * seconds;
    _speed.y += (tiltY * Push - _speed.y * Drag) * seconds;
    _cup.x += _speed.x * seconds;
    _cup.y += _speed.y * seconds;
    if (keepOnPath()) {
        events |= Bump;
    }

    // The tea stays behind when the cup changes speed.
    _slosh_speed.x -= (_speed.x - before.x) * Lean;
    _slosh_speed.y -= (_speed.y - before.y) * Lean;
    _slosh_speed.x -= (Pace * Pace * _slosh.x + 2.0F * Damping * Pace * _slosh_speed.x) * seconds;
    _slosh_speed.y -= (Pace * Pace * _slosh.y + 2.0F * Damping * Pace * _slosh_speed.y) * seconds;
    _slosh.x += _slosh_speed.x * seconds;
    _slosh.y += _slosh_speed.y * seconds;

    const float over = std::hypot(_slosh.x, _slosh.y) - rim();
    if (over > 0.0F) {
        _tea = std::max(0.0F, _tea - over * SpillRate * seconds);
        events |= Spill;
    }

    _seconds_left     = std::max(0.0F, _seconds_left - seconds);
    const Vector goal = _path[_path_length - 1];
    if (_tea < LeastTea) {
        _tea = 0.0F;
        change(Phase::Empty);
        events |= Emptied;
    } else if (std::hypot(goal.x - _cup.x, goal.y - _cup.y) < ArrivalReach) {
        _last_points = static_cast<int>(std::lround(_tea * 100.0F));
        _score += _last_points;
        ++_served;
        change(Phase::Served);
        events |= Delivered;
    }
    if (_seconds_left <= 0.0F) {
        change(Phase::Over);
    }
    return events;
}

}  // namespace tea_time
