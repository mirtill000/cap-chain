/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "lighthouse_rules.h"

#include <algorithm>
#include <cmath>

namespace {

// Until the hardest part.
constexpr float HardestSeconds   = 95.0F;
constexpr float FirstInterval    = 4.0F;
constexpr float LastInterval     = 1.7F;
constexpr float FirstSpeed       = 8.0F;
constexpr float LastSpeed        = 19.0F;
constexpr float SteamerSpeed     = 0.7F;
constexpr float SteamerLight     = 2.0F;
constexpr float LongestDrift     = 5.0F;
constexpr float LeavingSpeed     = 55.0F;
constexpr float DarkeningSeconds = 6.0F;
// Part of the boat that is enough to be lit.
constexpr float BoatDegrees = 3.0F;
// Between two boats, to see them well.
constexpr float BoatGap = 24.0F;
// The first ones come alone, from the front.
constexpr int EasyBoats = 2;
// Boats side by side, for the wide beam.
constexpr int ConvoyAfter     = 5;
constexpr int ConvoyBoats     = 3;
constexpr float ConvoyPart    = 0.3F;
constexpr float ConvoyDegrees = 17.0F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

float turnBetween(float from, float to)
{
    return std::remainder(to - from, 360.0F);
}

}  // namespace

namespace lighthouse {

void Rules::start(std::uint32_t seed)
{
    _random       = motion_game::Random(seed);
    _boats        = {};
    _last_boat    = 0;
    _wide         = false;
    _over         = false;
    _lives        = Lives;
    _saved        = 0;
    _launched     = 0;
    _score        = 0;
    _next_boat    = 0.6F;
    _seconds_left = GameSeconds;
}

float Rules::difficulty() const
{
    return std::min(1.0F, (GameSeconds - _seconds_left) / HardestSeconds);
}

std::uint8_t Rules::launchBoats()
{
    const float side = _launched < EasyBoats ? 40.0F : SeaDegrees;
    float angle      = 0.0F;
    for (int attempt = 0; attempt < 8; ++attempt) {
        angle           = _random.between(-side, side);
        const bool free = std::none_of(_boats.begin(), _boats.end(), [angle](const Boat& boat) {
            return boat.state == BoatState::Coming && std::abs(boat.angle - angle) < BoatGap;
        });
        if (free) {
            break;
        }
    }
    Boat boat;
    boat.state    = BoatState::Coming;
    boat.angle    = angle;
    boat.distance = SeaRadius;
    boat.drift    = _random.between(-LongestDrift, LongestDrift);
    boat.speed    = mix(FirstSpeed, LastSpeed, difficulty()) * _random.between(0.85F, 1.15F);
    if (_launched >= ConvoyAfter && _random.part() < ConvoyPart) {
        // Together towards the middle of the sea.
        const float step = angle > 0.0F ? -ConvoyDegrees : ConvoyDegrees;
        boat.drift       = 0.0F;
        for (int index = 0; index < ConvoyBoats; ++index) {
            launch(boat);
            boat.angle += step;
        }
        // They come in the time of two.
        _next_boat = 1.0F;
        return NoEvent;
    }
    boat.steamer = _launched > EasyBoats && _random.part() < 0.25F;
    if (boat.steamer) {
        boat.speed *= SteamerSpeed;
    }
    return launch(boat) && boat.steamer ? SteamerAppears : NoEvent;
}

bool Rules::launch(const Boat& boat)
{
    const auto place =
        std::find_if(_boats.begin(), _boats.end(), [](const Boat& other) { return other.state == BoatState::None; });
    if (place == _boats.end()) {
        return false;
    }
    *place     = boat;
    _last_boat = static_cast<std::size_t>(place - _boats.begin());
    ++_launched;
    return true;
}

std::uint8_t Rules::sail(Boat& boat, float angle, float seconds)
{
    boat.seconds += seconds;
    boat.lit = false;
    if (boat.state == BoatState::Leaving) {
        boat.distance += LeavingSpeed * std::min(1.0F, boat.seconds * 2.0F) * seconds;
        if (boat.distance > SeaRadius) {
            boat.state = BoatState::None;
        }
        return NoEvent;
    }
    if (boat.state == BoatState::Sinking) {
        if (boat.seconds >= SinkSeconds) {
            boat.state = BoatState::None;
        }
        return NoEvent;
    }

    boat.distance -= boat.speed * seconds;
    boat.angle += boat.drift * seconds;
    if (std::abs(boat.angle) > SeaDegrees) {
        boat.angle = std::copysign(SeaDegrees, boat.angle);
        boat.drift = -boat.drift;
    }

    const Beam& light = beam();
    boat.lit = boat.distance <= light.reach && std::abs(turnBetween(angle, boat.angle)) <= light.degrees + BoatDegrees;
    if (boat.lit) {
        boat.light += seconds / (light.seconds * (boat.steamer ? SteamerLight : 1.0F));
    } else {
        boat.light = std::max(0.0F, boat.light - seconds / DarkeningSeconds);
    }
    if (boat.light >= 1.0F) {
        const float far = std::clamp((boat.distance - RocksRadius) / (SeaRadius - RocksRadius), 0.0F, 1.0F);
        boat.light      = 1.0F;
        boat.state      = BoatState::Leaving;
        boat.seconds    = 0.0F;
        ++_saved;
        _score += (boat.steamer ? SteamerPoints : SailPoints) + static_cast<int>(std::lround(far * FarPoints));
        return Saved;
    }
    if (boat.distance <= RocksRadius) {
        boat.state   = BoatState::Sinking;
        boat.seconds = 0.0F;
        _lives       = std::max(0, _lives - 1);
        return Wrecked;
    }
    return NoEvent;
}

std::uint8_t Rules::step(float angle, float seconds)
{
    if (_over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _next_boat -= seconds;
    if (_next_boat <= 0.0F) {
        _next_boat = 0.0F;
        events |= launchBoats();
        _next_boat += mix(FirstInterval, LastInterval, difficulty()) * _random.between(0.8F, 1.2F);
    }
    for (std::size_t index = 0; index < BoatCount; ++index) {
        if (_boats[index].state == BoatState::None) {
            continue;
        }
        const auto event = sail(_boats[index], angle, seconds);
        if (event != NoEvent) {
            _last_boat = index;
            events |= event;
        }
    }
    _seconds_left = std::max(0.0F, _seconds_left - seconds);
    if (_lives <= 0 || _seconds_left <= 0.0F) {
        _over = true;
    }
    return events;
}

}  // namespace lighthouse
