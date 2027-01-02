/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "glider_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians = 3.14159265F / 180.0F;

constexpr float StartHeight = 60.0F;
constexpr float Speed       = 27.0F;
constexpr float Lowest      = 28.0F;
constexpr float Highest     = 105.0F;
constexpr float Floor       = 8.0F;
constexpr float Ceiling     = 135.0F;

// The game is the hardest from this ring on.
constexpr float HardestRing = 26.0F;
constexpr float FirstRadius = 11.0F;
constexpr float LastRadius  = 7.0F;
constexpr float FirstTurn   = 14.0F;
constexpr float LastTurn    = 48.0F;
constexpr float FirstClimb  = 5.0F;
constexpr float LastClimb   = 19.0F;
constexpr float Nearest     = 85.0F;
constexpr float Farthest    = 115.0F;
constexpr float FirstWind   = 2.0F;
constexpr float LastWind    = 8.0F;
constexpr int CalmRings     = 3;
constexpr int WindRings     = 3;
// Seconds that a ring gives. In the end less than it takes to reach it.
constexpr float FirstGift = 4.8F;
constexpr float LastGift  = 2.7F;

constexpr float RingPoints   = 10.0F;
constexpr float CenterPoints = 10.0F;
constexpr float PerfectShare = 0.35F;
constexpr int MostRow        = 5;
constexpr float CruisePower  = 0.45F;
constexpr float LostDistance = 70.0F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

flight::Settings glider()
{
    flight::Settings settings;
    settings.stalls = false;
    settings.thrust = 8.0F;
    // Less speed traded for height: the rings matter more.
    settings.gravity      = 6.0F;
    settings.turning      = 2.8F;
    settings.maximumBank  = 48.0F;
    settings.maximumPitch = 28.0F;
    settings.response     = 4.0F;
    return settings;
}

}  // namespace

namespace sky_glider {

Rules::Rules() : _plane(glider())
{
}

void Rules::start(std::uint32_t seed)
{
    _random = motion_game::Random(seed);
    // On its own, so that the rings are the same whichever of them are missed.
    _wind_random = motion_game::Random(seed ^ 0x5A17C0DEU);
    flight::State state;
    state.height = StartHeight;
    state.speed  = Speed;
    _plane.start(state);
    _wind         = {};
    _wind_goal    = {};
    _made         = 0;
    _boost        = 0.0F;
    _boost_rest   = 0.0F;
    _seconds_left = FirstTime;
    _time         = 0.0F;
    _over         = false;
    _passed       = 0;
    _row          = 0;
    _last_points  = 0;
    _score        = 0;
    _rings[0]     = {0.0F, 110.0F, StartHeight, 0.0F, FirstRadius};
    for (std::size_t index = 1; index < RingCount; ++index) {
        _rings[index] = after(_rings[index - 1]);
    }
}

float Rules::boostReady() const
{
    return 1.0F - _boost_rest / BoostRest;
}

Ring Rules::after(const Ring& ring)
{
    ++_made;
    const float hard     = std::min(1.0F, static_cast<float>(_made) / HardestRing);
    const float turn     = mix(FirstTurn, LastTurn, hard) * _random.between(-1.0F, 1.0F);
    const float distance = _random.between(Nearest, Farthest);
    const float way      = (ring.heading + turn) * Radians;
    Ring next;
    next.x = ring.x + std::sin(way) * distance;
    next.y = ring.y + std::cos(way) * distance;
    next.height =
        std::clamp(ring.height + mix(FirstClimb, LastClimb, hard) * _random.between(-1.0F, 1.0F), Lowest, Highest);
    next.heading = ring.heading + turn;
    next.radius  = mix(FirstRadius, LastRadius, hard);
    return next;
}

void Rules::changeWind()
{
    // Across the way to the next ring.
    const float hard = std::min(1.0F, static_cast<float>(_made) / HardestRing);
    const float side = (_wind_random.part() < 0.5F ? -1.0F : 1.0F) * mix(FirstWind, LastWind, hard);
    const float way  = _rings[0].heading * Radians;
    _wind_goal       = {std::cos(way) * side, -std::sin(way) * side, 0.0F};
}

void Rules::nextRing()
{
    for (std::size_t index = 1; index < RingCount; ++index) {
        _rings[index - 1] = _rings[index];
    }
    _rings[RingCount - 1] = after(_rings[RingCount - 1]);
}

std::uint8_t Rules::step(float roll, float noseUp, bool boost, float seconds)
{
    if (_over) {
        return NoEvent;
    }
    std::uint8_t events = NoEvent;
    _boost              = std::max(0.0F, _boost - seconds);
    if (_boost <= 0.0F) {
        _boost_rest = std::max(0.0F, _boost_rest - seconds);
        if (boost && _boost_rest <= 0.0F) {
            _boost      = BoostSeconds;
            _boost_rest = BoostRest;
            events |= Boosted;
        }
    }
    const float change = std::min(1.0F, seconds * 1.5F);
    _wind.x += (_wind_goal.x - _wind.x) * change;
    _wind.y += (_wind_goal.y - _wind.y) * change;

    const flight::State before = _plane.state();
    // Not into the ground and not out of the sky.
    if (before.height < Floor) {
        noseUp = std::max(noseUp, 0.4F);
    } else if (before.height > Ceiling) {
        noseUp = std::min(noseUp, -0.2F);
    }
    _plane.step({roll, noseUp, _boost > 0.0F ? 1.0F : CruisePower, false}, _wind, seconds);
    const flight::State& now = _plane.state();

    const Ring ring    = _rings[0];
    const float sine   = std::sin(ring.heading * Radians);
    const float cosine = std::cos(ring.heading * Radians);
    const auto ahead   = [&](const flight::State& state) {
        return (state.x - ring.x) * sine + (state.y - ring.y) * cosine;
    };
    const float from = ahead(before);
    const float to   = ahead(now);
    const float side = (now.x - ring.x) * cosine - (now.y - ring.y) * sine;
    const float away = std::hypot(side, now.height - ring.height);
    if (from < 0.0F && to >= 0.0F && away <= ring.radius) {
        const float part   = away / ring.radius;
        const bool perfect = part <= PerfectShare;
        _row               = perfect ? std::min(_row + 1, MostRow) : 0;
        _last_points       = static_cast<int>(std::lround(RingPoints + CenterPoints * (1.0F - part))) + _row * 2;
        _score += _last_points;
        ++_passed;
        const float hard = std::min(1.0F, static_cast<float>(_passed) / HardestRing);
        _seconds_left    = std::min(MostTime, _seconds_left + mix(FirstGift, LastGift, hard));
        nextRing();
        events |= Through | (perfect ? Perfect : NoEvent);
        if (_passed >= CalmRings && _passed % WindRings == 0) {
            changeWind();
            events |= NewWind;
        }
    } else if (to >= ring.radius * 0.5F || std::abs(side) > LostDistance + std::max(0.0F, -to)) {
        // Beside it or far away: on to the next.
        _row = 0;
        nextRing();
        events |= Lost;
    }

    _time += seconds;
    _seconds_left = std::max(0.0F, _seconds_left - seconds);
    if (_seconds_left <= 0.0F || _time >= LongestGame) {
        _over = true;
    }
    return events;
}

}  // namespace sky_glider
