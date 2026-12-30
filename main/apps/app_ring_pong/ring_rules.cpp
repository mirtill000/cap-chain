/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ring_rules.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ring_pong {

namespace {

constexpr float Radians      = 3.14159265F / 180.0F;
constexpr float FirstSpeed   = 130.0F;
constexpr float LastSpeed    = 400.0F;
constexpr float FasterPerHit = 1.06F;
constexpr float WidePaddle   = 24.0F;
constexpr float NarrowPaddle = 6.0F;
constexpr float NarrowPerHit = 0.7F;
constexpr float PaddleMargin = 3.0F;
constexpr float Spin         = 52.0F;
constexpr float ServeSeconds = 1.2F;
constexpr float LostSeconds  = 0.9F;
constexpr float ServeAim     = 35.0F;

Vector onCircle(float degrees, float radius)
{
    return {std::sin(degrees * Radians) * radius, -std::cos(degrees * Radians) * radius};
}

float difference(float first, float second)
{
    return std::remainder(first - second, 360.0F);
}

}  // namespace

void Rules::start(std::uint32_t seed, bool serves)
{
    *this   = Rules{};
    _random = motion_game::Random(seed);
    wait(serves);
}

void Rules::wait(bool serves)
{
    _phase   = Phase::Serving;
    _seconds = 0.0F;
    _ball    = {};
    _serves  = serves;
    _rally   = 0;
}

float Rules::paddleDegrees() const
{
    return std::max(NarrowPaddle, WidePaddle - NarrowPerHit * static_cast<float>(_rally));
}

float Rules::serveProgress() const
{
    return _phase == Phase::Serving ? std::min(1.0F, _seconds / ServeSeconds) : 0.0F;
}

void Rules::aim(float degrees)
{
    const Vector goal  = onCircle(degrees, HitRadius);
    const float across = goal.x - _ball.x;
    const float down   = goal.y - _ball.y;
    const float length = std::max(1.0F, std::hypot(across, down));
    _direction         = {across / length, down / length};
}

// Towards the other one, that is at the top.
void Rules::launch(const Vector& from, float landing, float speed)
{
    _phase   = Phase::Going;
    _ball    = from;
    _landing = std::clamp(landing, -FarthestAim, FarthestAim);
    _speed   = speed;
    aim(_landing);
    News news;
    news.x       = -from.x;
    news.y       = -from.y;
    news.landing = _landing;
    news.speed   = speed;
    news.missed  = _missed;
    _news        = news;
}

std::uint8_t Rules::step(float angle, float seconds)
{
    if (_phase == Phase::Over) {
        return 0;
    }
    _seconds += seconds;
    _paddle = std::clamp(difference(angle, 0.0F), -FarthestPaddle, FarthestPaddle);
    if (_phase == Phase::Serving) {
        if (_serves && _seconds >= ServeSeconds) {
            launch({}, _random.between(-ServeAim, ServeAim), FirstSpeed);
            return Served;
        }
        return 0;
    }
    if (_phase == Phase::Lost) {
        _ball.x += _direction.x * _speed * seconds;
        _ball.y += _direction.y * _speed * seconds;
        if (_seconds >= LostSeconds) {
            if (_missed >= PointsToWin || _points >= PointsToWin) {
                _phase = Phase::Over;
                return Ended;
            }
            wait(_serves);
        }
        return 0;
    }

    _ball.x += _direction.x * _speed * seconds;
    _ball.y += _direction.y * _speed * seconds;
    const float radius = std::hypot(_ball.x, _ball.y);
    if (radius < HitRadius) {
        return 0;
    }
    if (_phase == Phase::Going) {
        _ball = {_ball.x * HitRadius / radius, _ball.y * HitRadius / radius};
        return 0;
    }
    const float place  = difference(std::atan2(_ball.x, -_ball.y) / Radians, 180.0F);
    const float offset = difference(place, _paddle);
    const float half   = paddleDegrees() + PaddleMargin;
    if (std::abs(offset) <= half) {
        ++_rally;
        // Straight through the center, turned by the side of the paddle that hits.
        launch({_ball.x * HitRadius / radius, _ball.y * HitRadius / radius}, place * 0.45F - offset / half * Spin,
               std::min(LastSpeed, _speed * FasterPerHit));
        return Hit;
    }
    if (radius > FieldRadius) {
        ++_missed;
        _phase   = Phase::Lost;
        _seconds = 0.0F;
        // Who misses serves.
        _serves = true;
        News news;
        news.kind   = News::Kind::Point;
        news.missed = _missed;
        _news       = news;
        return Missed;
    }
    return 0;
}

std::uint8_t Rules::receive(const News& news)
{
    if (_phase == Phase::Over) {
        return 0;
    }
    if (news.kind == News::Kind::Point) {
        if (news.missed <= _points) {
            return 0;
        }
        _points  = news.missed;
        _phase   = Phase::Lost;
        _seconds = 0.0F;
        _serves  = false;
        return Won;
    }
    const bool serve = news.x == 0.0F && news.y == 0.0F;
    _rally           = serve ? 0 : _rally + 1;
    _phase           = Phase::Coming;
    _ball            = {std::clamp(news.x, -HitRadius, HitRadius), std::clamp(news.y, -HitRadius, HitRadius)};
    _landing         = std::clamp(news.landing, -FarthestAim, FarthestAim);
    _speed           = std::clamp(news.speed, FirstSpeed * 0.5F, LastSpeed);
    aim(180.0F + _landing);
    return serve ? Served : TheirHit;
}

std::optional<News> Rules::takeNews()
{
    return std::exchange(_news, std::nullopt);
}

}  // namespace ring_pong
