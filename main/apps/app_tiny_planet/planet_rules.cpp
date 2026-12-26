/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "planet_rules.h"

#include <algorithm>
#include <cmath>

// Distances and speeds follow the radius of the planet: a large planet lives in a large world.
namespace {

constexpr float HardestSeconds = 90.0F;
constexpr float TopSpeed       = 5.5F;
constexpr float Response       = 4.0F;
// Out of the screen, whose corners are 7 radiuses away.
constexpr float NewFrom  = 7.6F;
constexpr float NewTo    = 9.5F;
constexpr float GoneFrom = 12.0F;

constexpr float SmallFrom     = 0.28F;
constexpr float SmallTo       = 0.8F;
constexpr float LargeFrom     = 1.3F;
constexpr float LargeTo       = 2.2F;
constexpr float FirstLarge    = 0.14F;
constexpr float LastLarge     = 0.4F;
constexpr float FirstDrift    = 0.4F;
constexpr float LastDrift     = 1.0F;
constexpr float Attraction    = 16.0F;
constexpr float SidewaysDrag  = 2.5F;
constexpr float LargePull     = 2.0F;
constexpr float LargePullFrom = 1.6F;

// Part of the area of a body that is kept.
constexpr float Food      = 0.14F;
constexpr float Shrinking = 0.9F;

constexpr float KilometersPerRadius = 200.0F;

float length(const tiny_planet::Vector& vector)
{
    return std::sqrt(vector.x * vector.x + vector.y * vector.y);
}

}  // namespace

namespace tiny_planet {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _bodies       = {};
    _last         = {};
    _radius       = FirstRadius;
    _speed        = {};
    _travelled    = {};
    _hurt         = 0.0F;
    _pull         = 0.0F;
    _pull_rest    = 0.0F;
    _seconds_left = GameSeconds;
    _eaten        = 0;
    _over         = false;
    for (auto& body : _bodies) {
        add(body, true);
    }
}

int Rules::score() const
{
    return static_cast<int>(std::lround(_radius * KilometersPerRadius));
}

float Rules::difficulty() const
{
    return std::min(1.0F, (GameSeconds - _seconds_left) / HardestSeconds);
}

void Rules::add(Body& body, bool anywhere)
{
    const float hard = difficulty();
    const bool large = !anywhere && _random.part() < FirstLarge + (LastLarge - FirstLarge) * hard;
    body.radius      = _radius * (large ? _random.between(LargeFrom, LargeTo) : _random.between(SmallFrom, SmallTo));
    body.look        = static_cast<std::uint8_t>(_random.part() * 12.0F);
    for (int attempt = 0; attempt < 8; ++attempt) {
        // More often on the way of the planet.
        float angle = _random.between(-3.14159F, 3.14159F);
        if (!anywhere && length(_speed) > _radius) {
            angle = std::atan2(_speed.y, _speed.x) + angle * 0.45F;
        }
        const float distance = _radius * (anywhere ? _random.between(4.0F, NewTo) : _random.between(NewFrom, NewTo));
        body.place           = {std::cos(angle) * distance, std::sin(angle) * distance};
        const bool free      = std::none_of(_bodies.begin(), _bodies.end(), [&body](const Body& other) {
            return &other != &body && other.radius > 0.0F &&
                   length({other.place.x - body.place.x, other.place.y - body.place.y}) <
                       (other.radius + body.radius) * 1.2F;
        });
        if (free) {
            break;
        }
    }
    const float drift = _radius * (FirstDrift + (LastDrift - FirstDrift) * hard) * _random.between(0.4F, 1.0F);
    const float way   = _random.between(-3.14159F, 3.14159F);
    body.speed        = {std::cos(way) * drift, std::sin(way) * drift};
}

std::uint8_t Rules::step(float tiltX, float tiltY, bool pull, float seconds)
{
    if (_over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _hurt               = std::max(0.0F, _hurt - seconds);
    if (_pull > 0.0F) {
        _pull = std::max(0.0F, _pull - seconds);
    } else {
        _pull_rest = std::max(0.0F, _pull_rest - seconds);
        if (pull && _pull_rest <= 0.0F) {
            _pull      = PullSeconds;
            _pull_rest = PullRest;
            events |= Pulled;
        }
    }

    const float change = std::min(1.0F, Response * seconds);
    _speed.x += (tiltX * TopSpeed * _radius - _speed.x) * change;
    _speed.y += (tiltY * TopSpeed * _radius - _speed.y) * change;

    const float reach = _pull > 0.0F ? PullReach : Reach;
    for (auto& body : _bodies) {
        const float distance = std::max(0.001F, length(body.place));
        const Vector to      = {-body.place.x / distance, -body.place.y / distance};
        if (edible(body)) {
            if (distance < reach * _radius) {
                const float force =
                    Attraction * _radius * (_pull > 0.0F ? 1.8F : 1.0F) * (1.0F - 0.7F * distance / (reach * _radius));
                body.speed.x += to.x * force * seconds;
                body.speed.y += to.y * force * seconds;
                // It falls in, instead of turning around the planet.
                const float across = body.speed.x * to.y - body.speed.y * to.x;
                const float lost   = across * std::min(1.0F, SidewaysDrag * seconds);
                body.speed.x -= to.y * lost;
                body.speed.y += to.x * lost;
            }
        } else if (distance < LargePullFrom * (body.radius + _radius) && !hurt()) {
            _speed.x -= to.x * LargePull * _radius * seconds;
            _speed.y -= to.y * LargePull * _radius * seconds;
        }
        body.place.x += (body.speed.x - _speed.x) * seconds;
        body.place.y += (body.speed.y - _speed.y) * seconds;
    }
    _travelled.x += _speed.x * seconds;
    _travelled.y += _speed.y * seconds;

    for (auto& body : _bodies) {
        const float distance = std::max(0.001F, length(body.place));
        if (edible(body)) {
            if (distance < _radius + body.radius * 0.3F) {
                _radius = std::sqrt(_radius * _radius + body.radius * body.radius * Food);
                ++_eaten;
                _last = body;
                add(body, false);
                events |= Grown;
                continue;
            }
        } else if (!hurt() && distance < _radius + body.radius * 0.92F) {
            const Vector out = {body.place.x / distance, body.place.y / distance};
            _last            = body;
            _radius *= Shrinking;
            _hurt  = HurtSeconds;
            _speed = {-out.x * TopSpeed * _radius, -out.y * TopSpeed * _radius};
            events |= Hit;
            if (_radius < SmallestRadius) {
                _over = true;
            }
        }
        if (distance > GoneFrom * _radius) {
            add(body, false);
        }
    }
    _seconds_left = std::max(0.0F, _seconds_left - seconds);
    if (_seconds_left <= 0.0F) {
        _over = true;
    }
    return events;
}

}  // namespace tiny_planet
