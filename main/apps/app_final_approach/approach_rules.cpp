/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "approach_rules.h"

#include <algorithm>
#include <apps/common/motion_game/random.h>
#include <cmath>

namespace {

constexpr float Degrees = 180.0F / 3.14159265F;

constexpr float StartY        = -1450.0F;
constexpr float StartHeight   = 108.0F;
constexpr float StartSpeed    = 31.0F;
constexpr float StartSide     = 110.0F;
constexpr float WeakestWind   = 0.8F;
constexpr float StrongestWind = 5.5F;
// Near the ground the gusts are weaker.
constexpr float CalmHeight = 25.0F;

// Worse than this is a crash.
constexpr float HardestTouch = 3.4F;
constexpr float LargestBank  = 13.0F;
constexpr float BrakeSpeed   = 8.0F;

constexpr float SoftPoints   = 35.0F;
constexpr float CenterPoints = 25.0F;
constexpr float PlacePoints  = 20.0F;
constexpr float SpeedPoints  = 10.0F;
constexpr float DriftPoints  = 10.0F;
constexpr float WindPoints   = 20.0F;

// All the points up to the first value, none from the second.
float share(float value, float best, float worst)
{
    return std::clamp((worst - value) / (worst - best), 0.0F, 1.0F);
}

flight::Settings planeSettings()
{
    flight::Settings settings;
    settings.maximumPitch = 13.0F;
    settings.maximumBank  = 28.0F;
    settings.response     = 3.0F;
    return settings;
}

}  // namespace

namespace final_approach {

Rules::Rules() : _plane(planeSettings())
{
}

void Rules::start(std::uint32_t seed)
{
    motion_game::Random random(seed);
    const float side = random.part() < 0.5F ? -1.0F : 1.0F;
    flight::State state;
    state.x      = random.between(-StartSide, StartSide);
    state.y      = StartY;
    state.height = StartHeight;
    state.speed  = StartSpeed;
    _plane.start(state);
    // Across the runway, and against the plane as it should be.
    _wind          = {side * random.between(WeakestWind, StrongestWind), -random.between(0.0F, 3.0F), 0.0F};
    _air           = _wind;
    _gust_start    = random.between(0.0F, 100.0F);
    _time          = 0.0F;
    _phase_seconds = 0.0F;
    _power         = 3;
    _flaps         = false;
    _sink          = 0.0F;
    _score         = 0;
    _outcome       = Outcome::None;
    _phase         = Phase::Flying;
}

float Rules::glide() const
{
    const auto& state = _plane.state();
    return std::atan2(state.height, std::max(1.0F, AimY - state.y)) * Degrees;
}

std::uint8_t Rules::end(Outcome outcome)
{
    _outcome       = outcome;
    _phase_seconds = 0.0F;
    _phase         = outcome == Outcome::Landed ? Phase::Rolling : Phase::Crashed;
    return outcome == Outcome::Landed ? Touchdown : (outcome == Outcome::Missed ? NoEvent : Crash);
}

std::uint8_t Rules::touch()
{
    const auto& state = _plane.state();
    _sink             = std::max(0.0F, -state.climb);
    if (std::abs(state.x) > RunwayWidth / 2.0F || state.y < 0.0F || state.y > RunwayLength) {
        return end(Outcome::OffRunway);
    }
    if (_sink > HardestTouch) {
        return end(Outcome::TooHard);
    }
    if (std::abs(state.bank) > LargestBank) {
        return end(Outcome::WingDown);
    }
    const float drift = std::abs(state.speed * std::sin(state.heading / Degrees) + _air.x);
    const float wind  = (std::abs(_wind.x) - WeakestWind) / (StrongestWind - WeakestWind);
    float points      = SoftPoints * share(_sink, 0.7F, 2.6F);
    points += CenterPoints * share(std::abs(state.x), 1.5F, RunwayWidth / 2.0F);
    points += PlacePoints * share(std::abs(state.y - AimY), 45.0F, 280.0F);
    points += SpeedPoints * share(state.speed, 25.0F, 36.0F);
    points += DriftPoints * share(drift, 0.8F, 5.0F);
    // A strong wind makes a good landing worth more.
    points *= 1.0F + WindPoints / 100.0F * wind;
    _score = static_cast<int>(std::lround(points));
    return end(Outcome::Landed);
}

std::uint8_t Rules::step(const Input& input, float seconds)
{
    if (_phase == Phase::Over) {
        return NoEvent;
    }
    _time += seconds;
    _phase_seconds += seconds;
    if (_phase == Phase::Crashed) {
        if (_phase_seconds >= CrashSeconds) {
            _phase = Phase::Over;
        }
        return NoEvent;
    }
    if (_phase == Phase::Rolling) {
        flight::State state = _plane.state();
        state.height        = 0.0F;
        state.climb         = 0.0F;
        state.speed         = std::max(0.0F, state.speed - BrakeSpeed * seconds);
        state.y += state.speed * seconds;
        const float level = std::min(1.0F, 4.0F * seconds);
        const float turn  = state.heading > 180.0F ? 360.0F - state.heading : -state.heading;
        state.heading += turn * level;
        state.pitch -= state.pitch * level;
        state.bank -= state.bank * level;
        _plane.start(state);
        if (_phase_seconds >= RollSeconds) {
            _phase = Phase::Over;
        }
        return NoEvent;
    }

    _power = std::clamp(_power + input.powerChange, 0, PowerLevels);
    if (input.moveFlaps) {
        _flaps = !_flaps;
    }
    const float gust   = std::abs(_wind.x) * (0.25F + 0.75F * std::min(1.0F, _plane.state().height / CalmHeight));
    const float moment = _gust_start + _time;
    _air.x             = _wind.x + gust * 0.35F * (std::sin(moment * 0.9F) + 0.6F * std::sin(moment * 2.3F));
    _air.y             = _wind.y;
    _air.z             = gust * 0.16F * std::sin(moment * 1.7F);

    const bool stalled = _plane.state().stalled;
    _plane.step({input.roll, input.noseUp, static_cast<float>(_power) / static_cast<float>(PowerLevels), _flaps}, _air,
                seconds);
    std::uint8_t events = !stalled && _plane.state().stalled ? Stall : NoEvent;
    if (_plane.state().height <= 0.0F) {
        events |= touch();
        flight::State state = _plane.state();
        state.height        = 0.0F;
        _plane.start(state);
    } else if (_plane.state().y > RunwayLength || _time >= LongestGame) {
        events |= end(Outcome::Missed);
    }
    return events;
}

}  // namespace final_approach
