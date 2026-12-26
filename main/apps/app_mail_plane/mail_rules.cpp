/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "mail_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

constexpr float Pace         = 40.0F;
constexpr float PaceChange   = 14.0F;
constexpr float TurnSpeed    = 105.0F;
constexpr float TurnResponse = 6.0F;
// It turns back by itself out of here.
constexpr float FlyRadius = 112.0F;

// A parcel keeps this much of the speed of the plane, and takes all of the wind.
constexpr float KeptSpeed   = 0.55F;
constexpr float FirstWind   = 0.0F;
constexpr float LastWind    = 24.0F;
constexpr float WindSeconds = 18.0F;
constexpr int HelpedParcels = 3;

constexpr float HouseDistance = 45.0F;
constexpr float HouseRadius   = 70.0F;
constexpr float FirstPatience = 30.0F;
constexpr float LastPatience  = 19.0F;
constexpr float OrderPause    = 1.2F;

constexpr float RoofPoints   = 10.0F;
constexpr float CenterPoints = 10.0F;
constexpr int GardenPoints   = 5;
constexpr int RowPoints      = 2;
constexpr int MostRow        = 5;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

float distance(const mail_plane::Vector& a, const mail_plane::Vector& b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

}  // namespace

namespace mail_plane {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _plane        = {IslandX, 214.0F};
    _heading      = 0.0F;
    _bank         = 0.0F;
    _pace         = Pace;
    _parcels      = {};
    _wind         = {};
    _wind_goal    = {};
    _until_wind   = WindSeconds;
    _until_order  = OrderPause;
    _reload       = 0.0F;
    _seconds_left = GameSeconds;
    _last_place   = {};
    _last_points  = 0;
    _delivered    = 0;
    _row          = 0;
    _score        = 0;
    build();
    order();
}

void Rules::build()
{
    // One in the middle and the others around it, never too near.
    const float first = _random.between(0.0F, 360.0F);
    for (std::size_t index = 0; index < HouseCount; ++index) {
        House house;
        house.look = static_cast<std::uint8_t>(index);
        if (index == 0) {
            house.place = {IslandX + _random.between(-8.0F, 8.0F), IslandY + _random.between(-8.0F, 8.0F)};
        } else {
            const float degrees = first + static_cast<float>(index) * 360.0F / static_cast<float>(HouseCount - 1) +
                                  _random.between(-7.0F, 7.0F);
            const float away = _random.between(HouseDistance + 14.0F, HouseRadius);
            house.place = {IslandX + std::sin(degrees * Radians) * away, IslandY - std::cos(degrees * Radians) * away};
        }
        _houses[index] = house;
    }
}

bool Rules::order()
{
    std::array<std::size_t, HouseCount> free{};
    std::size_t count = 0;
    for (std::size_t index = 0; index < HouseCount; ++index) {
        // Not under the plane.
        if (_houses[index].waiting <= 0.0F && distance(_houses[index].place, _plane) > 60.0F) {
            free[count++] = index;
        }
    }
    if (count == 0) {
        return false;
    }
    const auto chosen = std::min(count - 1, static_cast<std::size_t>(_random.part() * static_cast<float>(count)));
    auto& house       = _houses[free[chosen]];
    const float hard  = 1.0F - _seconds_left / GameSeconds;
    house.patience    = mix(FirstPatience, LastPatience, hard);
    house.waiting     = house.patience;
    return true;
}

void Rules::changeWind()
{
    const float hard     = std::min(1.0F, (1.0F - _seconds_left / GameSeconds) * 1.4F);
    const float strength = mix(FirstWind, LastWind, hard) * _random.between(0.7F, 1.0F);
    const float way      = _random.between(0.0F, 360.0F) * Radians;
    _wind_goal           = {std::sin(way) * strength, -std::cos(way) * strength};
}

Vector Rules::speed() const
{
    return {std::sin(_heading * Radians) * _pace, -std::cos(_heading * Radians) * _pace};
}

Vector Rules::landing() const
{
    const Vector moving = speed();
    return {_plane.x + (moving.x * KeptSpeed + _wind.x) * FallSeconds,
            _plane.y + (moving.y * KeptSpeed + _wind.y) * FallSeconds};
}

bool Rules::helped() const
{
    return _delivered < HelpedParcels;
}

std::uint8_t Rules::land(const Vector& place)
{
    _last_place  = place;
    _last_points = 0;
    for (auto& house : _houses) {
        const float away = distance(house.place, place);
        if (house.waiting <= 0.0F || away > GardenRadius) {
            continue;
        }
        house.waiting = 0.0F;
        ++_delivered;
        if (away <= RoofRadius) {
            _row         = std::min(_row + 1, MostRow);
            _last_points = static_cast<int>(std::lround(RoofPoints + CenterPoints * (1.0F - away / RoofRadius))) +
                           (_row - 1) * RowPoints;
        } else {
            _row         = 0;
            _last_points = GardenPoints;
        }
        _score += _last_points;
        return away <= RoofRadius ? OnRoof : InGarden;
    }
    _row = 0;
    return Wasted;
}

std::uint8_t Rules::step(float turn, float faster, bool drop, float seconds)
{
    if (over()) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    turn                = std::clamp(turn, -1.0F, 1.0F);
    const Vector home   = {IslandX - _plane.x, IslandY - _plane.y};
    if (std::hypot(home.x, home.y) > FlyRadius) {
        const Vector moving = speed();
        const float across  = moving.x * home.y - moving.y * home.x;
        if (moving.x * home.x + moving.y * home.y < 0.0F) {
            turn = across >= 0.0F ? 1.3F : -1.3F;
        }
    }
    _bank += (turn - _bank) * std::min(1.0F, TurnResponse * seconds);
    _heading += _bank * TurnSpeed * seconds;
    _heading -= 360.0F * std::floor(_heading / 360.0F);
    _pace += (Pace + PaceChange * std::clamp(faster, -1.0F, 1.0F) - _pace) * std::min(1.0F, 3.0F * seconds);
    const Vector moving = speed();
    _plane.x += moving.x * seconds;
    _plane.y += moving.y * seconds;

    const float change = std::min(1.0F, seconds);
    _wind.x += (_wind_goal.x - _wind.x) * change;
    _wind.y += (_wind_goal.y - _wind.y) * change;
    _until_wind -= seconds;
    if (_until_wind <= 0.0F) {
        _until_wind = WindSeconds;
        changeWind();
        events |= NewWind;
    }

    for (auto& parcel : _parcels) {
        if (parcel.left <= 0.0F) {
            continue;
        }
        const float moved = std::min(seconds, parcel.left);
        parcel.place.x += parcel.speed.x * moved;
        parcel.place.y += parcel.speed.y * moved;
        parcel.left -= seconds;
        if (parcel.left <= 0.0F) {
            parcel.left = 0.0F;
            events |= land(parcel.place);
        }
    }

    _reload = std::max(0.0F, _reload - seconds);
    if (drop && _reload <= 0.0F) {
        const auto free =
            std::find_if(_parcels.begin(), _parcels.end(), [](const Parcel& parcel) { return parcel.left <= 0.0F; });
        if (free != _parcels.end()) {
            *free   = {_plane, {moving.x * KeptSpeed + _wind.x, moving.y * KeptSpeed + _wind.y}, FallSeconds};
            _reload = ReloadTime;
            events |= Dropped;
        }
    }

    int waiting = 0;
    for (auto& house : _houses) {
        if (house.waiting <= 0.0F) {
            continue;
        }
        house.waiting -= seconds;
        if (house.waiting <= 0.0F) {
            house.waiting = 0.0F;
            _row          = 0;
            events |= Late;
        } else {
            ++waiting;
        }
    }
    // One at the start, then two, then three together.
    const int wanted = _seconds_left > 85.0F ? 1 : (_seconds_left > 45.0F ? 2 : 3);
    if (waiting < wanted) {
        _until_order -= seconds;
        if (_until_order <= 0.0F) {
            _until_order = OrderPause;
            if (order()) {
                events |= NewOrder;
            }
        }
    }
    _seconds_left = std::max(0.0F, _seconds_left - seconds);
    return events;
}

}  // namespace mail_plane
