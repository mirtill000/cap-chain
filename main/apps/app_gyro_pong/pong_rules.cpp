/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pong_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians       = 3.14159265F / 180.0F;
constexpr float SlowestSpeed  = 125.0F;
constexpr float FastestSpeed  = 380.0F;
constexpr float FasterPerHit  = 1.035F;
constexpr float SlowerPerLoss = 0.8F;
constexpr float WidestPaddle  = 25.0F;
constexpr float NarrowPaddle  = 14.0F;
// The ball is wider than its center.
constexpr float PaddleMargin  = 3.0F;
constexpr float ServeSeconds  = 1.1F;
constexpr float LostSeconds   = 0.7F;
constexpr float LargestTurn   = 100.0F;
constexpr float LargestAim    = 62.0F;
constexpr float Spin          = 48.0F;
constexpr float FirstLanding  = 45.0F;
constexpr float LandingChange = 38.0F;
// The player must be able to turn in time, and must have to.
constexpr float TurnPerSecond  = 125.0F;
constexpr float LeastChange    = 16.0F;
constexpr float FarthestStar   = 52.0F;
constexpr float NearestNewStar = 40.0F;

gyro_pong::Vector onCircle(float degrees, float radius)
{
    return {std::sin(degrees * Radians) * radius, -std::cos(degrees * Radians) * radius};
}

// From -180 to 180, clockwise from the top.
float angleOf(const gyro_pong::Vector& place)
{
    return std::atan2(place.x, -place.y) / Radians;
}

float difference(float first, float second)
{
    return std::remainder(first - second, 360.0F);
}

float distance(const gyro_pong::Vector& first, const gyro_pong::Vector& second)
{
    return std::hypot(first.x - second.x, first.y - second.y);
}

}  // namespace

namespace gyro_pong {

float Rules::random(float from, float to)
{
    _random ^= _random << 13U;
    _random ^= _random >> 17U;
    _random ^= _random << 5U;
    return from + (to - from) * static_cast<float>(_random >> 16U) / 65535.0F;
}

void Rules::start(std::uint32_t seed)
{
    _random       = seed == 0 ? 1 : seed;
    _lives        = Lives;
    _hits         = 0;
    _score        = 0;
    _pace         = 1.0F;
    _seconds_left = GameSeconds;
    _ball         = {};
    _star         = {};
    placeStar();
    serve(0.0F);
}

float Rules::speed() const
{
    return std::min(SlowestSpeed * _pace, FastestSpeed);
}

float Rules::paddleDegrees() const
{
    return std::max(NarrowPaddle, WidestPaddle - 0.35F * static_cast<float>(_hits));
}

float Rules::serveProgress() const
{
    return _phase == Phase::Serving ? std::min(_phase_seconds / ServeSeconds, 1.0F) : 0.0F;
}

void Rules::serve(float angle)
{
    _phase         = Phase::Serving;
    _phase_seconds = 0.0F;
    _ball          = {};
    // Near the paddle, wherever the device was left.
    const float held = std::clamp(difference(angle, 0.0F), -LargestTurn, LargestTurn);
    _landing         = std::clamp(held + random(-FirstLanding, FirstLanding), -LargestTurn, LargestTurn);
    _to_wall         = false;
    aim(180.0F + _landing);
}

void Rules::placeStar()
{
    const Vector before = _star;
    // A few tries are enough to go elsewhere.
    for (int count = 0; count < 8; ++count) {
        _star = onCircle(random(0.0F, 360.0F), random(12.0F, FarthestStar));
        if (distance(_star, before) >= NearestNewStar) {
            break;
        }
    }
}

void Rules::aim(float degrees)
{
    const Vector goal  = onCircle(degrees, HitRadius);
    const float length = std::max(distance(goal, _ball), 1.0F);
    _direction         = {(goal.x - _ball.x) / length, (goal.y - _ball.y) / length};
}

// The side of the paddle that is hit turns the ball, so that the player can aim at the star.
void Rules::bounceOnPaddle(float offset)
{
    _pace *= FasterPerHit;
    // From the open side, straight through the center.
    const float opposite = difference(angleOf(_ball), 180.0F);
    _to_wall             = true;
    aim(std::clamp(opposite * 0.5F - offset * Spin, -LargestAim, LargestAim));
}

void Rules::bounceOnWall(float angle)
{
    // The mirror of the direction, a little changed.
    const Vector normal  = {_ball.x / HitRadius, _ball.y / HitRadius};
    const float along    = _direction.x * normal.x + _direction.y * normal.y;
    const Vector mirror  = {_direction.x - 2.0F * along * normal.x, _direction.y - 2.0F * along * normal.y};
    const float inside   = -2.0F * (_ball.x * mirror.x + _ball.y * mirror.y);
    const Vector arrival = {_ball.x + mirror.x * inside, _ball.y + mirror.y * inside};
    const float natural  = std::clamp(difference(angleOf(arrival), 180.0F), -LargestTurn, LargestTurn);
    float wanted         = natural + random(-LandingChange, LandingChange);

    const float held   = difference(angle, 0.0F);
    const float time   = distance(onCircle(180.0F + wanted, HitRadius), _ball) / speed();
    const float widest = std::max(LeastChange + 4.0F, TurnPerSecond * time);
    float change       = std::clamp(wanted - held, -widest, widest);
    if (std::abs(change) < LeastChange) {
        change = std::copysign(LeastChange, change);
    }
    if (std::abs(held + change) > LargestTurn) {
        change = std::copysign(std::max(LeastChange, std::abs(change)), -held);
    }
    _landing = std::clamp(held + change, -LargestTurn, LargestTurn);
    _to_wall = false;
    aim(180.0F + _landing);
}

std::uint8_t Rules::step(float angle, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _phase_seconds += seconds;
    _seconds_left = std::max(0.0F, _seconds_left - seconds);
    if (_seconds_left <= 0.0F) {
        _phase = Phase::Over;
        return TimeOver;
    }
    if (_phase == Phase::Serving) {
        if (_phase_seconds >= ServeSeconds) {
            _phase = Phase::Flying;
            events |= Served;
        }
        return events;
    }

    _ball.x += _direction.x * speed() * seconds;
    _ball.y += _direction.y * speed() * seconds;
    if (_phase == Phase::Lost) {
        if (_phase_seconds >= LostSeconds) {
            if (_lives == 0) {
                _phase = Phase::Over;
                events |= LastLost;
            } else {
                serve(angle);
            }
        }
        return events;
    }

    if (distance(_ball, _star) <= BallRadius + StarRadius) {
        _score += StarPoints;
        placeStar();
        events |= Star;
    }
    const float radius = std::hypot(_ball.x, _ball.y);
    if (radius < HitRadius) {
        return events;
    }
    if (_to_wall) {
        _ball = {_ball.x * HitRadius / radius, _ball.y * HitRadius / radius};
        bounceOnWall(angle);
        return static_cast<std::uint8_t>(events | WallHit);
    }
    // A late paddle still saves the ball until it is out.
    const float offset = difference(angleOf(_ball), 180.0F + angle);
    if (std::abs(offset) <= paddleDegrees() + PaddleMargin) {
        _ball = {_ball.x * HitRadius / radius, _ball.y * HitRadius / radius};
        ++_hits;
        _score += HitPoints;
        bounceOnPaddle(offset / (paddleDegrees() + PaddleMargin));
        events |= Hit;
    } else if (radius > FieldRadius) {
        --_lives;
        _pace          = std::max(1.0F, _pace * SlowerPerLoss);
        _phase         = Phase::Lost;
        _phase_seconds = 0.0F;
        events |= Missed;
    }
    return events;
}

}  // namespace gyro_pong
