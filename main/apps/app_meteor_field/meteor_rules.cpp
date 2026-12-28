/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "meteor_rules.h"

#include <algorithm>
#include <cmath>

namespace meteor_field {

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

constexpr std::array<float, 3> Radii      = {9.0F, 16.0F, 26.0F};
constexpr std::array<int, 3> Points       = {40, 20, 10};
constexpr std::array<float, 3> SlowSpeeds = {38.0F, 28.0F, 18.0F};
constexpr std::array<float, 3> FastSpeeds = {66.0F, 48.0F, 32.0F};

constexpr float TurnSpeed    = 430.0F;
constexpr float LeastTilt    = 0.12F;
constexpr float Acceleration = 210.0F;
constexpr float Drag         = 0.75F;
constexpr float MaximumSpeed = 150.0F;

constexpr float ShotSpeed     = 235.0F;
constexpr float ShotLife      = 0.62F;
constexpr float ReloadSeconds = 0.24F;
constexpr float TripleAngle   = 14.0F;

constexpr float WavePause    = 1.6F;
constexpr float GoneSeconds  = 1.3F;
constexpr float FreeRoom     = 78.0F;
constexpr int WavePoints     = 50;
constexpr int StarPoints     = 30;
constexpr int StarEvery      = 9;
constexpr int MaximumFirst   = 7;
constexpr float WaveFaster   = 0.09F;
constexpr float FastestWaves = 1.7F;

float wrapped(float value)
{
    value = std::fmod(value, FieldSize);
    return value < 0.0F ? value + FieldSize : value;
}

float turnBetween(float from, float to)
{
    return std::remainder(to - from, 360.0F);
}

template <typename Thing>
void move(Thing& thing, float seconds)
{
    thing.x = wrapped(thing.x + thing.speedX * seconds);
    thing.y = wrapped(thing.y + thing.speedY * seconds);
}

bool touching(float x1, float y1, float x2, float y2, float reach)
{
    const float across = shortWay(x1, x2);
    const float down   = shortWay(y1, y2);
    return across * across + down * down < reach * reach;
}

}  // namespace

float rockRadius(int size)
{
    return Radii[static_cast<std::size_t>(std::clamp(size, 0, 2))];
}

float shortWay(float from, float to)
{
    return std::remainder(to - from, FieldSize);
}

void Rules::start(std::uint32_t seed)
{
    *this   = Rules{};
    _random = motion_game::Random(seed);
    _shield = ShieldSeconds;
    startWave();
}

void Rules::startWave()
{
    ++_wave;
    const int count = std::min(2 + _wave, MaximumFirst);
    for (int index = 0; index < count; ++index) {
        float x = 0.0F;
        float y = 0.0F;
        // Never on the ship.
        for (int attempt = 0; attempt < 20; ++attempt) {
            x = _random.between(0.0F, FieldSize);
            y = _random.between(0.0F, FieldSize);
            if (!touching(x, y, _ship.x, _ship.y, FreeRoom)) {
                break;
            }
        }
        addRock(x, y, 2, _random.between(0.0F, 360.0F));
    }
}

void Rules::addRock(float x, float y, int size, float direction)
{
    const auto rock = std::find_if(_rocks.begin(), _rocks.end(), [](const Rock& other) { return !other.alive(); });
    if (rock == _rocks.end()) {
        return;
    }
    const auto place   = static_cast<std::size_t>(size);
    const float faster = std::min(1.0F + WaveFaster * static_cast<float>(_wave - 1), FastestWaves);
    const float speed  = _random.between(SlowSpeeds[place], FastSpeeds[place]) * faster;
    rock->x            = wrapped(x);
    rock->y            = wrapped(y);
    rock->speedX       = std::sin(direction * Radians) * speed;
    rock->speedY       = -std::cos(direction * Radians) * speed;
    rock->angle        = _random.between(0.0F, 360.0F);
    rock->spin         = _random.between(-70.0F, 70.0F);
    rock->size         = size;
    rock->kind         = static_cast<std::uint8_t>(std::min(3.0F, _random.between(0.0F, 4.0F)));
}

std::uint8_t Rules::step(float tilt_x, float tilt_y, bool fire, float seconds)
{
    if (over()) {
        return 0;
    }
    _time += seconds;
    _shield    = std::max(0.0F, _shield - seconds);
    _triple    = std::max(0.0F, _triple - seconds);
    _star_left = std::max(0.0F, _star_left - seconds);
    for (auto& rock : _rocks) {
        if (rock.alive()) {
            move(rock, seconds);
            rock.angle += rock.spin * seconds;
        }
    }
    for (auto& shot : _shots) {
        if (shot.left > 0.0F) {
            shot.left -= seconds;
            move(shot, seconds);
        }
    }

    std::uint8_t events = 0;
    if (_gone > 0.0F) {
        _gone -= seconds;
        if (_gone <= 0.0F) {
            _gone   = 0.0F;
            _ship   = {};
            _shield = ShieldSeconds;
        }
    } else {
        moveShip(tilt_x, tilt_y, seconds);
        events |= shoot(fire, seconds);
    }
    events |= checkShots();
    if (_gone <= 0.0F) {
        events |= checkShip();
    }

    if (std::none_of(_rocks.begin(), _rocks.end(), [](const Rock& rock) { return rock.alive(); })) {
        if (_pause <= 0.0F) {
            _pause       = WavePause;
            _last_points = WavePoints * _wave;
            _score += _last_points;
            events |= Cleared;
        } else {
            _pause -= seconds;
            if (_pause <= 0.0F) {
                startWave();
            }
        }
    }
    return events;
}

void Rules::moveShip(float tilt_x, float tilt_y, float seconds)
{
    const float tilt = std::min(1.0F, std::hypot(tilt_x, tilt_y));
    _ship.thrust     = 0.0F;
    if (tilt > LeastTilt) {
        // It turns to the side that goes down, and pushes once it looks there.
        const float wanted = std::atan2(tilt_x, -tilt_y) / Radians;
        const float turn   = turnBetween(_ship.heading, wanted);
        const float most   = TurnSpeed * seconds;
        _ship.heading += std::clamp(turn, -most, most);
        _ship.heading = std::remainder(_ship.heading, 360.0F);
        _ship.thrust  = (tilt - LeastTilt) / (1.0F - LeastTilt) *
                       std::max(0.0F, std::cos(turnBetween(_ship.heading, wanted) * Radians));
    }
    const float push = Acceleration * _ship.thrust * seconds;
    _ship.speedX += std::sin(_ship.heading * Radians) * push;
    _ship.speedY -= std::cos(_ship.heading * Radians) * push;
    const float kept = std::exp(-Drag * seconds);
    _ship.speedX *= kept;
    _ship.speedY *= kept;
    const float speed = std::hypot(_ship.speedX, _ship.speedY);
    if (speed > MaximumSpeed) {
        _ship.speedX *= MaximumSpeed / speed;
        _ship.speedY *= MaximumSpeed / speed;
    }
    move(_ship, seconds);
}

std::uint8_t Rules::shoot(bool fire, float seconds)
{
    _reload = std::max(0.0F, _reload - seconds);
    if (!fire || _reload > 0.0F) {
        return 0;
    }
    _reload = ReloadSeconds;
    addShot(_ship.heading);
    if (_triple > 0.0F) {
        addShot(_ship.heading - TripleAngle);
        addShot(_ship.heading + TripleAngle);
    }
    return Fired;
}

void Rules::addShot(float degrees)
{
    const float sine   = std::sin(degrees * Radians);
    const float cosine = std::cos(degrees * Radians);
    auto& shot         = _shots[_next_shot];
    _next_shot         = (_next_shot + 1) % _shots.size();
    shot.x             = wrapped(_ship.x + sine * ShipRadius);
    shot.y             = wrapped(_ship.y - cosine * ShipRadius);
    shot.speedX        = sine * ShotSpeed + _ship.speedX * 0.5F;
    shot.speedY        = -cosine * ShotSpeed + _ship.speedY * 0.5F;
    shot.left          = ShotLife;
}

void Rules::breakRock(Rock& rock)
{
    const Rock broken = rock;
    rock.size         = -1;
    _event_x          = broken.x;
    _event_y          = broken.y;
    _event_size       = broken.size;
    if (broken.size > 0) {
        // Away from each other, to the two sides of the way it had.
        const float way = std::atan2(broken.speedX, -broken.speedY) / Radians;
        for (const float side : {-1.0F, 1.0F}) {
            const float direction = way + side * _random.between(35.0F, 85.0F);
            const float away      = rockRadius(broken.size - 1) * 0.6F;
            addRock(broken.x + std::sin(direction * Radians) * away, broken.y - std::cos(direction * Radians) * away,
                    broken.size - 1, direction);
        }
    }
    if (++_since_star >= StarEvery && _star_left <= 0.0F) {
        _since_star = 0;
        _star_x     = broken.x;
        _star_y     = broken.y;
        _star_left  = StarSeconds;
    }
}

std::uint8_t Rules::checkShots()
{
    std::uint8_t events = 0;
    for (auto& shot : _shots) {
        if (shot.left <= 0.0F) {
            continue;
        }
        for (auto& rock : _rocks) {
            if (!rock.alive() || !touching(shot.x, shot.y, rock.x, rock.y, rockRadius(rock.size) + 2.0F)) {
                continue;
            }
            shot.left    = 0.0F;
            _last_points = Points[static_cast<std::size_t>(rock.size)];
            _score += _last_points;
            breakRock(rock);
            events |= Broken;
            break;
        }
    }
    return events;
}

std::uint8_t Rules::checkShip()
{
    std::uint8_t events = 0;
    if (_star_left > 0.0F && touching(_ship.x, _ship.y, _star_x, _star_y, ShipRadius + StarRadius + 3.0F)) {
        _star_left = 0.0F;
        _triple    = TripleSeconds;
        _score += StarPoints;
        events |= Caught;
    }
    if (_shield > 0.0F) {
        return events;
    }
    for (auto& rock : _rocks) {
        // A little less than what is drawn: a corner that brushes past does not count.
        if (rock.alive() &&
            touching(_ship.x, _ship.y, rock.x, rock.y, rockRadius(rock.size) * 0.88F + ShipRadius * 0.7F)) {
            breakRock(rock);
            _event_x = _ship.x;
            _event_y = _ship.y;
            _triple  = 0.0F;
            _gone    = GoneSeconds;
            --_ships;
            return events | Crashed;
        }
    }
    return events;
}

}  // namespace meteor_field
