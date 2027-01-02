/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hole_rules.h"

#include <algorithm>
#include <cmath>

namespace black_hole {

namespace {

constexpr std::size_t MostThings = 1300;
constexpr float BlockHalf        = (BlockEvery - StreetWide) / 2.0F;
constexpr float CarSpeed         = 5.0F;
constexpr int PointsForSecond    = 10;
// Around the hole, in metres: what is small slides towards it.
constexpr float PullWide  = 1.0F;
constexpr float PullSpeed = 3.0F;

constexpr std::array<Shape, Kinds> Shapes = {{
    {0.45F, 0.35F, 0.35F, 0.6F, 1},
    {0.70F, 0.70F, 0.70F, 0.6F, 1},
    {0.90F, 0.45F, 1.10F, 0.5F, 2},
    {1.25F, 1.10F, 1.10F, 0.9F, 3},
    {1.80F, 1.70F, 1.70F, 3.5F, 5},
    {2.30F, 1.00F, 2.20F, 1.4F, 8},
    {3.10F, 1.30F, 3.30F, 2.4F, 13},
    {3.90F, 3.20F, 3.20F, 1.2F, 20},
    {5.00F, 3.80F, 4.60F, 5.0F, 32},
    {7.00F, 5.20F, 7.40F, 10.0F, 60},
    {9.20F, 7.60F, 7.60F, 22.0F, 120},
}};

// Slower and slower: the whole city is not enough to be larger than it.
float radiusOf(int mass)
{
    return FirstRadius * std::pow(1.0F + static_cast<float>(mass) / 5.0F, 0.37F);
}

}  // namespace

const Shape& shapeOf(Kind kind)
{
    return Shapes[static_cast<std::size_t>(kind)];
}

Rules::Rules()
{
    _things.reserve(MostThings);
}

void Rules::add(Kind kind, float x, float y, bool turned, const Vector& speed)
{
    if (_things.size() < MostThings) {
        _things.push_back({{x, y}, speed, kind, turned, static_cast<std::uint8_t>(_random.part() * 3.99F)});
    }
}

void Rules::buildBlock(const Vector& middle, Ground& ground)
{
    const auto at = [&](Kind kind, float x, float y, bool turned = false) {
        add(kind, middle.x + x, middle.y + y, turned);
    };
    const float edge = BlockHalf - 1.2F;
    const float what = _random.part();
    if (what < 0.24F) {
        // Trees around a fountain.
        ground = Ground::Park;
        at(Kind::Fountain, 0.0F, 0.0F);
        for (int side = 0; side < 4; ++side) {
            const float x = side % 2 == 0 ? -1.0F : 1.0F;
            const float y = side < 2 ? -1.0F : 1.0F;
            at(Kind::Tree, x * 7.5F + _random.between(-0.8F, 0.8F), y * 7.5F + _random.between(-0.8F, 0.8F));
            at(Kind::Bush, x * 7.8F, y * 2.6F);
            at(Kind::Bush, x * 3.4F, y * 8.0F);
            at(Kind::Bench, side < 2 ? x * 4.8F : 0.0F, side < 2 ? 0.0F : x * 4.8F, side >= 2);
        }
    } else if (what < 0.68F) {
        // Four houses with their gardens.
        ground = Ground::Garden;
        for (int side = 0; side < 4; ++side) {
            const float x = side % 2 == 0 ? -1.0F : 1.0F;
            const float y = side < 2 ? -1.0F : 1.0F;
            if (_random.part() < 0.82F) {
                at(Kind::House, x * 5.9F, y * 5.2F);
            } else {
                at(Kind::Tree, x * 7.0F, y * 7.0F);
                at(Kind::Tree, x * 4.0F, y * 4.0F);
                at(Kind::Bush, x * 7.2F, y * 3.4F);
                at(Kind::Bench, x * 3.6F, y * 8.2F, true);
            }
            at(Kind::Bush, x * 1.2F, y * _random.between(2.0F, 9.0F));
        }
    } else if (what < 0.86F) {
        // Two long buildings and a yard.
        ground = Ground::Paved;
        at(Kind::Block, -5.2F, 0.0F);
        if (_random.part() < 0.6F) {
            at(Kind::Block, 5.4F, 0.0F);
        } else {
            at(Kind::Van, 3.4F, -4.0F);
            at(Kind::Car, 6.8F, -4.0F);
            at(Kind::Car, 3.4F, 4.0F);
            at(Kind::Tree, 7.2F, 5.0F);
        }
    } else {
        ground = Ground::Paved;
        at(Kind::Tower, 0.0F, 0.0F);
        for (int side = 0; side < 4; ++side) {
            at(Kind::Tree, side % 2 == 0 ? -9.0F : 9.0F, side < 2 ? -9.0F : 9.0F);
        }
    }
    // Along the pavement.
    for (int side = 0; side < 4; ++side) {
        for (int index = 0; index < 5; ++index) {
            const float along  = _random.between(-edge + 1.0F, edge - 1.0F);
            const float out    = side < 2 ? -edge - 0.5F : edge + 0.5F;
            const float kind   = _random.part();
            const bool upright = side % 2 == 0;
            at(kind < 0.62F ? Kind::Cone : Kind::Bench, upright ? out : along, upright ? along : out, !upright);
        }
    }
}

void Rules::build()
{
    _things.clear();
    for (int row = 0; row < BlocksAcross; ++row) {
        for (int column = 0; column < BlocksAcross; ++column) {
            const Vector middle = {(static_cast<float>(column) + 0.5F) * BlockEvery - CityHalf,
                                   (static_cast<float>(row) + 0.5F) * BlockEvery - CityHalf};
            buildBlock(middle, _grounds[static_cast<std::size_t>(row * BlocksAcross + column)]);
        }
    }
    // Traffic, on the right side of the streets.
    for (int street = 1; street < BlocksAcross; ++street) {
        const float line = static_cast<float>(street) * BlockEvery - CityHalf;
        for (const bool upright : {true, false}) {
            for (const float way : {1.0F, -1.0F}) {
                for (int index = 0; index < 2; ++index) {
                    const float along = _random.between(-CityHalf, CityHalf);
                    const float pace  = way * CarSpeed * _random.between(0.7F, 1.2F);
                    const Kind kind   = _random.part() < 0.22F ? Kind::Van : Kind::Car;
                    if (upright) {
                        add(kind, line - way * 2.0F, along, false, {0.0F, pace});
                    } else {
                        add(kind, along, line + way * 2.0F, true, {pace, 0.0F});
                    }
                }
            }
        }
    }
    // Road works where it begins.
    for (int index = 0; index < 10; ++index) {
        const float angle = 0.628F * static_cast<float>(index) + _random.between(-0.15F, 0.15F);
        const float away  = index % 2 == 0 ? 3.0F : 5.5F;
        add(Kind::Cone, std::cos(angle) * away, std::sin(angle) * away);
    }
    for (int quarter = 0; quarter < 4; ++quarter) {
        // In the middle of a street, one in each quarter.
        const float street = (quarter % 2 == 0 ? -1.0F : 1.0F) * BlockEvery * (_random.part() < 0.5F ? 1.0F : 2.0F);
        const float along  = (quarter < 2 ? -1.0F : 1.0F) * _random.between(0.3F, 0.85F) * CityHalf;
        add(Kind::Clock, street, along);
    }
    _left = _things.size();
}

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _place        = {};
    _speed        = {};
    _radius       = FirstRadius;
    _newest       = Kind::Clock;
    _seconds_left = GameSeconds;
    _mass         = 0;
    _score        = 0;
    _swallowed    = 0;
    build();
}

void Rules::drive(Thing& thing, float seconds) const
{
    thing.place.x += thing.speed.x * seconds;
    thing.place.y += thing.speed.y * seconds;
    // Out of the city, and in again from the other side.
    for (float* place : {&thing.place.x, &thing.place.y}) {
        if (std::abs(*place) > CityHalf + 4.0F) {
            *place = *place > 0.0F ? -CityHalf - 4.0F : CityHalf + 4.0F;
        }
    }
}

std::uint8_t Rules::swallow(Thing& thing)
{
    const auto& shape = shapeOf(thing.kind);
    thing.fallen      = 0.001F;
    thing.speed       = {};
    _mass += shape.points;
    _score += shape.points;
    ++_swallowed;
    --_left;
    _radius             = radiusOf(_mass);
    std::uint8_t events = thing.kind < Kind::Car ? Small : Large;
    if (thing.kind == Kind::Clock) {
        _seconds_left += ClockSeconds;
        events |= Time;
    }
    while (_newest != Kind::Tower && fits(static_cast<Kind>(static_cast<int>(_newest) + 1))) {
        _newest = static_cast<Kind>(static_cast<int>(_newest) + 1);
        events |= Grown;
    }
    if (_left == 0) {
        _score += static_cast<int>(_seconds_left) * PointsForSecond;
        _seconds_left = 0.0F;
        events |= Cleared;
    }
    return events;
}

float Rules::towardsNext() const
{
    if (_newest == Kind::Tower) {
        return 1.0F;
    }
    const float from = std::max(FirstRadius, shapeOf(_newest).needs);
    const float to   = shapeOf(static_cast<Kind>(static_cast<int>(_newest) + 1)).needs;
    return std::clamp((_radius - from) / (to - from), 0.0F, 1.0F);
}

std::uint8_t Rules::step(const Vector& tilt, float seconds)
{
    if (over()) {
        return NoEvent;
    }
    _seconds_left = std::max(0.0F, _seconds_left - seconds);

    // A larger one is quicker, but not as much as it is larger.
    const float pace = 7.0F + 1.5F * _radius;
    Vector wanted    = {std::clamp(tilt.x, -1.0F, 1.0F), std::clamp(tilt.y, -1.0F, 1.0F)};
    if (const float length = std::hypot(wanted.x, wanted.y); length > 1.0F) {
        wanted = {wanted.x / length, wanted.y / length};
    }
    const float change = std::min(1.0F, seconds * 6.0F);
    _speed.x += (wanted.x * pace - _speed.x) * change;
    _speed.y += (wanted.y * pace - _speed.y) * change;
    _place.x = std::clamp(_place.x + _speed.x * seconds, -CityHalf, CityHalf);
    _place.y = std::clamp(_place.y + _speed.y * seconds, -CityHalf, CityHalf);

    std::uint8_t events = NoEvent;
    for (auto& thing : _things) {
        if (thing.gone) {
            continue;
        }
        if (thing.fallen > 0.0F) {
            thing.fallen += seconds / FallSeconds;
            thing.place.x += (_place.x - thing.place.x) * std::min(1.0F, seconds * 9.0F);
            thing.place.y += (_place.y - thing.place.y) * std::min(1.0F, seconds * 9.0F);
            thing.gone = thing.fallen >= 1.0F;
            continue;
        }
        if (thing.speed.x != 0.0F || thing.speed.y != 0.0F) {
            drive(thing, seconds);
        }
        const float dx    = thing.place.x - _place.x;
        const float dy    = thing.place.y - _place.y;
        const float reach = _radius - shapeOf(thing.kind).needs * 0.3F;
        // Most of it must be over the hole.
        const float away = dx * dx + dy * dy;
        if (const float pull = _radius + PullWide; away < pull * pull && away > 0.01F && fits(thing.kind)) {
            const float part = PullSpeed * seconds / std::sqrt(away);
            thing.place.x -= dx * part;
            thing.place.y -= dy * part;
        }
        if (reach > 0.0F && away < reach * reach && fits(thing.kind) && !over()) {
            events |= swallow(thing);
        }
    }
    return events;
}

}  // namespace black_hole
