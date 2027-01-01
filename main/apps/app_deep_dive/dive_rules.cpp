/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "dive_rules.h"

#include <algorithm>
#include <cmath>

namespace deep_dive {

namespace {

constexpr float TopSpeed    = 78.0F;
constexpr float Response    = 2.6F;
constexpr float LayerHeight = 90.0F;
// Where the cave is the hardest.
constexpr float HardestDepth = 8000.0F;
constexpr float FirstHalf    = 78.0F;
constexpr float LastHalf     = 42.0F;
constexpr float Sway         = 95.0F;
constexpr float Bend         = 34.0F;
// The first part has only walls.
constexpr float QuietDepth = 260.0F;

constexpr float BubbleAir  = 12.0F;
constexpr float BumpAir    = 3.0F;
constexpr float BiteAir    = 8.0F;
constexpr float LowAirFrom = 10.0F;
constexpr float HurtTime   = 2.0F;
constexpr float HardBump   = 30.0F;

constexpr float TakeDistance = 19.0F;
constexpr float BiteDistance = 17.0F;
constexpr float FishRadius   = 9.0F;
constexpr float HearsFrom    = 105.0F;
constexpr float AwakeSeconds = 2.6F;
// A submarine so close wakes it up, also in silence.
constexpr float SmellsFrom   = 46.0F;
constexpr float SmellSeconds = 1.2F;
constexpr float FullSeconds  = 5.0F;
constexpr float FishSlow     = 52.0F;
constexpr float FishFast     = 80.0F;

float smooth(float part)
{
    return part * part * (3.0F - 2.0F * part);
}

float distance(const Vector& one, const Vector& other)
{
    return std::hypot(one.x - other.x, one.y - other.y);
}

}  // namespace

float Rules::noise(std::uint32_t kind, std::int32_t index) const
{
    std::uint32_t value = _seed ^ kind * 0x9E3779B9U ^ static_cast<std::uint32_t>(index) * 0x85EBCA6BU;
    value               = (value ^ value >> 15U) * 0x2C1B3C6DU;
    value               = (value ^ value >> 12U) * 0x297A2D39U;
    value ^= value >> 15U;
    return static_cast<float>(value >> 8U) / 16777215.0F;
}

float Rules::wave(std::uint32_t kind, float y, float length) const
{
    const float place = std::floor(y / length);
    const auto index  = static_cast<std::int32_t>(place);
    const float from  = noise(kind, index);
    return from + (noise(kind, index + 1) - from) * smooth(y / length - place);
}

float Rules::middle(float y) const
{
    // Straight at the start, so that the first seconds are easy.
    const float part = std::clamp(y / 300.0F, 0.0F, 1.0F);
    return ((wave(1, y, 260.0F) - 0.5F) * 2.0F * Sway + (wave(2, y, 95.0F) - 0.5F) * 2.0F * Bend) * part;
}

float Rules::half(float y) const
{
    const float hard = std::clamp(y / HardestDepth, 0.0F, 1.0F);
    return (FirstHalf + (LastHalf - FirstHalf) * hard) * (0.78F + 0.44F * wave(3, y, 130.0F));
}

float Rules::leftWall(float y) const
{
    return middle(y) - half(y);
}

float Rules::rightWall(float y) const
{
    return middle(y) + half(y);
}

int Rules::metres() const
{
    return static_cast<int>(_deepest / MetrePixels);
}

float Rules::pingReady() const
{
    return 1.0F - _wait / PingEvery;
}

float Rules::shown(const Vector& place) const
{
    float most = 0.0F;
    for (const auto& ping : _pings) {
        if (ping.age < 0.0F) {
            continue;
        }
        const float away = distance(ping.from, place);
        const float late = ping.age - away / PingSpeed;
        if (away < PingReach && late >= 0.0F) {
            const float weaker = 1.0F - 0.5F * away / PingReach;
            most               = std::max(most, weaker * (1.0F - late / (PingSeconds - PingReach / PingSpeed)));
        }
    }
    return std::max(0.0F, most);
}

void Rules::start(std::uint32_t seed)
{
    *this = Rules{};
    _seed = seed | 1U;
    _layers.fill(-1000);
    for (std::int32_t layer = 0; layer < static_cast<std::int32_t>(LayerCount) - 2; ++layer) {
        fill(layer);
    }
}

void Rules::fill(std::int32_t layer)
{
    if (layer < 0) {
        return;
    }
    const auto slot = static_cast<std::size_t>(layer) % LayerCount;
    if (_layers[slot] == layer) {
        return;
    }
    _layers[slot]    = layer;
    const float top  = static_cast<float>(layer) * LayerHeight;
    const float hard = std::clamp(top / HardestDepth, 0.0F, 1.0F);
    for (std::size_t index = 0; index < ThingsInLayer; ++index) {
        auto& thing      = _things[slot * ThingsInLayer + index];
        thing            = {};
        const auto place = layer * static_cast<std::int32_t>(ThingsInLayer) + static_cast<std::int32_t>(index);
        const float luck = noise(4, place);
        if (top < QuietDepth) {
            continue;
        }
        // One bubble, one pearl and up to two fish, if they are lucky.
        if (index == 0 && luck < 0.5F - 0.17F * hard) {
            thing.kind = Kind::Bubble;
        } else if (index == 1 && luck < 0.5F) {
            thing.kind = Kind::Pearl;
        } else if (index == 2 && luck < 0.3F + 0.5F * hard) {
            thing.kind = Kind::Fish;
        } else if (index == 3 && luck < 0.55F * hard) {
            thing.kind = Kind::Fish;
        }
        thing.place.y = top + LayerHeight * noise(5, place);
        // Near the walls, so that they must be looked for.
        const float across = noise(6, place) * 2.0F - 1.0F;
        const float side   = index < 2 ? (across < 0.0F ? -0.6F : 0.6F) + across * 0.25F : across * 0.8F;
        thing.place.x      = middle(thing.place.y) + side * (half(thing.place.y) - 12.0F);
        keepInside(thing.place, 12.0F);
        thing.goal = thing.place;
    }
}

bool Rules::keepInside(Vector& place, float radius) const
{
    // The walls are never flat: the narrowest of three heights is enough.
    float left  = leftWall(place.y);
    float right = rightWall(place.y);
    for (const float side : {-0.7F, 0.7F}) {
        left  = std::max(left, leftWall(place.y + side * radius) - radius * 0.3F);
        right = std::min(right, rightWall(place.y + side * radius) + radius * 0.3F);
    }
    const float before = place.x;
    place.x = right - left < 2.0F * radius ? (left + right) / 2.0F : std::clamp(place.x, left + radius, right - radius);
    return place.x != before;
}

void Rules::moveFish(Thing& fish, float seconds)
{
    fish.awake       = std::max(0.0F, fish.awake - seconds);
    fish.full        = std::max(0.0F, fish.full - seconds);
    const float hard = std::clamp(fish.place.y / HardestDepth, 0.0F, 1.0F);
    float pace       = 0.0F;
    Vector goal      = fish.goal;
    if (fish.full > 0.0F) {
        // Away from the submarine.
        goal = {2.0F * fish.place.x - _place.x, 2.0F * fish.place.y - _place.y};
        pace = FishSlow;
    } else if (fish.awake > 0.0F) {
        pace = FishSlow + (FishFast - FishSlow) * hard;
    }
    const float away = distance(goal, fish.place);
    if (pace > 0.0F && away > 1.0F) {
        const float part = std::min(1.0F, pace * seconds / away);
        fish.left        = goal.x < fish.place.x;
        fish.place.x += (goal.x - fish.place.x) * part;
        fish.place.y += (goal.y - fish.place.y) * part;
        keepInside(fish.place, FishRadius);
    }
}

std::uint16_t Rules::step(Vector tilt, bool ping, float seconds)
{
    if (over()) {
        return NoEvent;
    }
    std::uint16_t events = NoEvent;
    _time += seconds;
    _wait      = std::max(0.0F, _wait - seconds);
    _hurt      = std::max(0.0F, _hurt - seconds);
    _bump_wait = std::max(0.0F, _bump_wait - seconds);
    for (auto& item : _pings) {
        if (item.age >= 0.0F && (item.age += seconds) > PingSeconds) {
            item.age = -1.0F;
        }
    }

    const float change = std::min(1.0F, Response * seconds);
    _speed.x += (tilt.x * TopSpeed - _speed.x) * change;
    _speed.y += (tilt.y * TopSpeed - _speed.y) * change;
    const float before = _place.x;
    _place.x += _speed.x * seconds;
    _place.y += _speed.y * seconds;
    if (_place.y < 0.0F) {
        _place.y = 0.0F;
        _speed.y = std::max(0.0F, _speed.y);
    }
    const float wanted = _place.x;
    if (keepInside(_place, SubRadius)) {
        // How fast it meets the wall, also going down on a slope.
        const float hit = std::abs(_place.x - wanted) / seconds;
        if (hit > HardBump && _bump_wait <= 0.0F) {
            _air -= BumpAir;
            _bump_wait = 1.0F;
            _last      = _place;
            events |= Bumped;
        }
        _speed.x = (_place.x - before) / seconds * 0.3F;
        _speed.y *= std::exp(-3.0F * seconds);
    }
    _deepest = std::max(_deepest, _place.y);

    const auto layer = static_cast<std::int32_t>(_place.y / LayerHeight);
    for (std::int32_t ahead = -2; ahead <= 3; ++ahead) {
        fill(layer + ahead);
    }

    if (ping && _wait <= 0.0F) {
        _wait    = PingEvery;
        auto old = std::max_element(_pings.begin(), _pings.end(), [](const Ping& one, const Ping& other) {
            return (one.age < 0.0F ? 99.0F : one.age) < (other.age < 0.0F ? 99.0F : other.age);
        });
        *old     = {_place, 0.0F};
        events |= Pinged;
    }

    for (auto& thing : _things) {
        if (thing.kind == Kind::Nothing) {
            continue;
        }
        const float away = distance(thing.place, _place);
        if (thing.kind == Kind::Fish) {
            for (const auto& item : _pings) {
                // The sound passes over it now.
                const float heard = distance(item.from, thing.place);
                if (item.age >= 0.0F && heard < HearsFrom && std::abs(item.age * PingSpeed - heard) < 6.0F) {
                    if (thing.awake <= 0.0F) {
                        events |= Woken;
                    }
                    thing.awake = AwakeSeconds;
                    thing.goal  = item.from;
                }
            }
            if (away < SmellsFrom && thing.full <= 0.0F) {
                if (thing.awake <= 0.0F) {
                    events |= Woken;
                }
                thing.awake = std::max(thing.awake, SmellSeconds);
                thing.goal  = _place;
            }
            moveFish(thing, seconds);
            if (away < BiteDistance && thing.full <= 0.0F && _hurt <= 0.0F) {
                _air -= BiteAir;
                _hurt      = HurtTime;
                thing.full = FullSeconds;
                _last      = thing.place;
                events |= Bitten;
            }
        } else if (away < TakeDistance) {
            _last = thing.place;
            if (thing.kind == Kind::Bubble) {
                _air = std::min(MostAir, _air + BubbleAir);
                events |= Air;
            } else {
                ++_pearls;
                events |= Pearl;
            }
            thing.kind = Kind::Nothing;
        }
    }
    _air = std::max(0.0F, _air - seconds);
    if (_air < LowAirFrom && !_low) {
        events |= LowAir;
    }
    _low = _air < LowAirFrom;
    return events;
}

}  // namespace deep_dive
