/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pet_games.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pet {

namespace {

constexpr float FastestRun   = 190.0F;
constexpr float Quickness    = 9.0F;
constexpr float SlowestFall  = 62.0F;
constexpr float FastestFall  = 112.0F;
constexpr float LongestPause = 1.05F;
constexpr float ShortPause   = 0.55F;
constexpr int ChiliEvery     = 4;
constexpr float Pi           = 3.14159265F;

constexpr float ShowSeconds = 1.3F;
constexpr float TellSeconds = 1.5F;
constexpr float LiftSeconds = 0.25F;
constexpr int FirstSwaps    = 3;

}  // namespace

/* --------------------------------- Berries -------------------------------- */

void Berries::start(std::uint32_t seed)
{
    *this   = {};
    _random = motion_game::Random(seed);
    _left   = Length;
    _pause  = 0.3F;
}

std::uint8_t Berries::step(float seconds, float tilt)
{
    if (!playing()) {
        return Nothing;
    }
    std::uint8_t events = Nothing;
    const float done    = 1.0F - _left / Length;
    _left               = std::max(0.0F, _left - seconds);
    _burning            = std::max(0.0F, _burning - seconds);

    const float wanted = burning() ? 0.0F : std::clamp(tilt * 1.6F, -1.0F, 1.0F) * FastestRun;
    _speed += (wanted - _speed) * std::min(1.0F, seconds * Quickness);
    _x += _speed * seconds;
    if (std::abs(_x) > Reach) {
        _x     = std::clamp(_x, -Reach, Reach);
        _speed = 0.0F;
    }
    _stride += _speed * seconds * 0.16F;

    _pause -= seconds;
    if (_pause <= 0.0F) {
        _pause          = LongestPause + (ShortPause - LongestPause) * done;
        const auto free = std::find_if(_items.begin(), _items.end(), [](const Item& item) { return !item.flying; });
        if (free != _items.end()) {
            ++_thrown;
            *free = {_random.between(-Reach, Reach), Top, _thrown % ChiliEvery == 0, true};
        }
    }
    for (auto& item : _items) {
        if (!item.flying) {
            continue;
        }
        const float before = item.y;
        item.y -= (SlowestFall + (FastestFall - SlowestFall) * done) * seconds;
        if (before > Mouth && item.y <= Mouth && std::abs(item.x - _x) <= Grasp && !burning()) {
            item.flying = false;
            if (item.chili) {
                _burning = Burning;
                events |= Burnt;
            } else {
                ++_eaten;
                events |= Eaten;
            }
        } else if (item.y <= 0.0F) {
            item.flying = false;
        }
    }
    return events;
}

/* ---------------------------------- Cups ---------------------------------- */

void Cups::start(std::uint32_t seed)
{
    *this   = {};
    _random = motion_game::Random(seed);
    for (int cup = 0; cup < Count; ++cup) {
        _place[static_cast<std::size_t>(cup)] = cup;
    }
    _berry = draw(Count);
    _phase = Phase::Show;
}

float Cups::swapSeconds() const
{
    return std::max(0.28F, 0.62F - 0.08F * static_cast<float>(_round));
}

int Cups::draw(int count)
{
    return std::min(static_cast<int>(_random.part() * static_cast<float>(count)), count - 1);
}

void Cups::swap()
{
    _one = draw(Count);
    _two = (_one + 1 + draw(Count - 1)) % Count;
    std::swap(_place[static_cast<std::size_t>(_one)], _place[static_cast<std::size_t>(_two)]);
    --_swaps;
    _time = 0.0F;
}

bool Cups::step(float seconds)
{
    _time += seconds;
    switch (_phase) {
        case Phase::Show:
            if (_time < ShowSeconds) {
                return false;
            }
            _phase = Phase::Mix;
            _swaps = FirstSwaps + _round;
            swap();
            return true;
        case Phase::Mix:
            if (_time < swapSeconds()) {
                return false;
            }
            if (_swaps > 0) {
                swap();
                return true;
            }
            _phase = Phase::Choose;
            _time  = 0.0F;
            return false;
        case Phase::Tell:
            if (_time < TellSeconds) {
                return false;
            }
            _time = 0.0F;
            if (++_round >= Rounds) {
                _phase = Phase::Over;
                return true;
            }
            _berry = draw(Count);
            _phase = Phase::Show;
            return true;
        case Phase::Choose:
        case Phase::Over:
            break;
    }
    return false;
}

bool Cups::choose(int place)
{
    if (_phase != Phase::Choose || place < 0 || place >= Count) {
        return false;
    }
    for (int cup = 0; cup < Count; ++cup) {
        if (_place[static_cast<std::size_t>(cup)] == place) {
            _chosen = cup;
        }
    }
    _right = _chosen == _berry;
    _found += _right ? 1 : 0;
    _phase = Phase::Tell;
    _time  = 0.0F;
    return true;
}

float Cups::placeOf(int cup) const
{
    const auto end = static_cast<float>(_place[static_cast<std::size_t>(cup)]);
    if (_phase != Phase::Mix || (cup != _one && cup != _two)) {
        return end;
    }
    const auto begin = static_cast<float>(_place[static_cast<std::size_t>(cup == _one ? _two : _one)]);
    const float part = std::min(1.0F, _time / swapSeconds());
    return begin + (end - begin) * (0.5F - 0.5F * std::cos(part * Pi));
}

float Cups::depthOf(int cup) const
{
    if (_phase != Phase::Mix || (cup != _one && cup != _two)) {
        return 0.0F;
    }
    const float way = std::sin(std::min(1.0F, _time / swapSeconds()) * Pi);
    return cup == _one ? way : -way;
}

float Cups::liftOf(int cup) const
{
    const auto shown = [this](float length) {
        return std::clamp(std::min(_time, length - _time) / LiftSeconds, 0.0F, 1.0F);
    };
    if (_phase == Phase::Show) {
        return cup == _berry ? shown(ShowSeconds) : 0.0F;
    }
    if (_phase == Phase::Tell) {
        return cup == _berry || cup == _chosen ? shown(TellSeconds) : 0.0F;
    }
    return 0.0F;
}

}  // namespace pet
