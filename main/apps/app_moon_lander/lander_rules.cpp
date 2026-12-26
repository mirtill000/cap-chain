/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "lander_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

// Pixels and seconds.
constexpr float FirstGravity  = 13.0F;
constexpr float LastGravity   = 20.0F;
constexpr float Thrust        = 42.0F;
constexpr float TankSeconds   = 13.0F;
constexpr float LastTank      = 0.65F;
constexpr float LargestAngle  = 70.0F;
constexpr float TurnSpeed     = 220.0F;
constexpr float TurnResponse  = 12.0F;
constexpr float StartHeight   = 74.0F;
constexpr float Ceiling       = 70.0F;
constexpr float HighestGround = 146.0F;
constexpr float LowestGround  = 206.0F;
constexpr int HardestMoon     = 6;

// Steps of the ground for the pads worth 1, 2 and 3 times.
constexpr std::array<std::size_t, 3> FirstPads = {6, 5, 4};
constexpr std::array<std::size_t, 3> LastPads  = {5, 4, 3};

constexpr float LandingPoints  = 40.0F;
constexpr float SoftPoints     = 30.0F;
constexpr float UprightPoints  = 15.0F;
constexpr float CenteredPoints = 15.0F;
constexpr float FuelPoints     = 30.0F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

}  // namespace

namespace moon_lander {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _seconds_left = GameSeconds;
    _landers      = Landers;
    _landings     = 0;
    _last_points  = 0;
    _score        = 0;
    nextMoon();
}

void Rules::change(Phase phase)
{
    _phase         = phase;
    _phase_seconds = 0.0F;
}

void Rules::nextMoon()
{
    const float hard = std::min(1.0F, static_cast<float>(_landings) / static_cast<float>(HardestMoon));
    layGround();
    const float side = _random.part() < 0.5F ? -1.0F : 1.0F;
    _x               = WorldWidth / 2.0F - side * _random.between(40.0F, 150.0F);
    _y               = StartHeight;
    _speed_x         = side * mix(8.0F, 26.0F, hard) * _random.between(0.7F, 1.0F);
    _speed_y         = 0.0F;
    _angle           = 0.0F;
    _fuel            = mix(1.0F, LastTank, hard);
    _gravity         = mix(FirstGravity, LastGravity, hard);
    _fault           = Fault::None;
    _burning         = false;
    change(Phase::Flying);
}

void Rules::layGround()
{
    // Halfway points, higher or lower than the line between their sides.
    constexpr std::size_t First = 16;
    for (std::size_t index = 0; index < PointCount; index += First) {
        _ground[index] = _random.between(HighestGround + 14.0F, LowestGround - 5.0F);
    }
    float rough = 24.0F;
    for (std::size_t half = First / 2; half > 0; half /= 2) {
        for (std::size_t index = half; index < PointCount; index += half * 2) {
            _ground[index] = (_ground[index - half] + _ground[index + half]) / 2.0F + _random.between(-rough, rough);
        }
        rough *= 0.6F;
    }
    for (float& height : _ground) {
        height = std::clamp(height, HighestGround, LowestGround);
    }

    // One pad in each third, in any order.
    std::array<std::size_t, 3> order = {0, 1, 2};
    for (std::size_t index = 2; index > 0; --index) {
        std::swap(order[index], order[static_cast<std::size_t>(_random.part() * (static_cast<float>(index) + 0.99F))]);
    }
    const bool hard = _landings >= HardestMoon / 2;
    for (std::size_t third = 0; third < _pads.size(); ++third) {
        const std::size_t kind  = order[third];
        const std::size_t width = hard ? LastPads[kind] : FirstPads[kind];
        const std::size_t room  = (PointCount - 1) / 3 - width - 1;
        const std::size_t from =
            third * (PointCount - 1) / 3 + 1 + static_cast<std::size_t>(_random.part() * static_cast<float>(room));
        const float height = _ground[from + width / 2];
        for (std::size_t index = from; index <= from + width; ++index) {
            _ground[index] = height;
        }
        _pads[third] = {static_cast<float>(from) * PointStep, static_cast<float>(width) * PointStep, height,
                        static_cast<int>(kind) + 1};
    }
}

float Rules::ground(float x) const
{
    const float place = std::clamp(x / PointStep, 0.0F, static_cast<float>(PointCount - 1) - 0.001F);
    const auto index  = static_cast<std::size_t>(place);
    return mix(_ground[index], _ground[index + 1], place - static_cast<float>(index));
}

bool Rules::safeSpeed() const
{
    return _speed_y <= SafeDown && std::abs(_speed_x) <= SafeSide;
}

bool Rules::safeAngle() const
{
    return std::abs(_angle) <= SafeAngle;
}

std::uint8_t Rules::crash(Fault fault)
{
    _fault       = fault;
    _burning     = false;
    _last_points = 0;
    --_landers;
    change(Phase::Crashed);
    return Crash;
}

std::uint8_t Rules::touch()
{
    const float sine          = std::sin(_angle * Radians);
    const float cosine        = std::cos(_angle * Radians);
    bool touching             = _y + 7.0F >= ground(_x);
    std::array<float, 2> feet = {};
    for (std::size_t side = 0; side < feet.size(); ++side) {
        const float across = side == 0 ? -FootX : FootX;
        feet[side]         = _x + across * cosine - FootY * sine;
        touching           = touching || _y + across * sine + FootY * cosine >= ground(feet[side]);
    }
    if (!touching) {
        return NoEvent;
    }
    const auto pad = std::find_if(_pads.begin(), _pads.end(), [&feet](const Pad& place) {
        return std::min(feet[0], feet[1]) >= place.x && std::max(feet[0], feet[1]) <= place.x + place.width;
    });
    if (pad == _pads.end()) {
        return crash(Fault::NoPad);
    }
    if (!safeSpeed()) {
        return crash(Fault::TooFast);
    }
    if (!safeAngle()) {
        return crash(Fault::Tilted);
    }
    // A gentle one is as good as none.
    _softness            = std::clamp((SafeDown - _speed_y) / (SafeDown - 8.0F), 0.0F, 1.0F);
    const float upright  = 1.0F - std::abs(_angle) / SafeAngle;
    const float centered = 1.0F - std::abs(_x - pad->x - pad->width / 2.0F) / (pad->width / 2.0F);
    const float points   = LandingPoints + SoftPoints * _softness + UprightPoints * upright +
                         CenteredPoints * std::max(0.0F, centered) + FuelPoints * _fuel;
    _last_points = static_cast<int>(std::lround(points)) * pad->times;
    _score += _last_points;
    ++_landings;
    _y       = pad->y - FootY;
    _speed_x = 0.0F;
    _speed_y = 0.0F;
    _burning = false;
    change(Phase::Landed);
    return Touchdown;
}

std::uint8_t Rules::step(float tilt, bool engine, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    _phase_seconds += seconds;
    if (_phase != Phase::Flying) {
        if (_phase == Phase::Landed) {
            _angle -= _angle * std::min(1.0F, 8.0F * seconds);
        }
        if (_phase_seconds < ShowSeconds) {
            return NoEvent;
        }
        if (_landers <= 0 || _seconds_left <= 0.0F) {
            change(Phase::Over);
            return NoEvent;
        }
        nextMoon();
        return NewMoon;
    }

    std::uint8_t events = NoEvent;
    // The last flight can be finished.
    _seconds_left    = std::max(0.0F, _seconds_left - seconds);
    const float turn = std::clamp((tilt * LargestAngle - _angle) * TurnResponse, -TurnSpeed, TurnSpeed);
    _angle += turn * seconds;
    _burning = engine && _fuel > 0.0F;
    if (_burning) {
        _fuel -= seconds / TankSeconds;
        if (_fuel <= 0.0F) {
            _fuel = 0.0F;
            events |= Dry;
        }
        _speed_x += std::sin(_angle * Radians) * Thrust * seconds;
        _speed_y -= std::cos(_angle * Radians) * Thrust * seconds;
    }
    _speed_y += _gravity * seconds;
    _x += _speed_x * seconds;
    _y += _speed_y * seconds;
    // Nowhere to go out of the picture.
    if (_x < FootX + 2.0F || _x > WorldWidth - FootX - 2.0F) {
        _x       = std::clamp(_x, FootX + 2.0F, WorldWidth - FootX - 2.0F);
        _speed_x = 0.0F;
    }
    if (_y < Ceiling) {
        _y       = Ceiling;
        _speed_y = std::max(0.0F, _speed_y);
    }
    return static_cast<std::uint8_t>(events | touch());
}

}  // namespace moon_lander
