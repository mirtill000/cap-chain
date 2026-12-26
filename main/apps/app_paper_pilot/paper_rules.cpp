/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "paper_rules.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float SlowThrow  = 9.0F;
constexpr float FastThrow  = 16.0F;
constexpr float HandHeight = 24.0F;
// The still air, for the plane.
constexpr float Sink = -0.8F;
// Too slow it falls faster and faster, even before the stall.
constexpr float SlowSpeed = 9.0F;
constexpr float SlowSink  = -2.4F;

constexpr float FirstGap     = 55.0F;
constexpr float LastGap      = 135.0F;
constexpr float FirstWidth   = 44.0F;
constexpr float LastWidth    = 28.0F;
constexpr float FirstLift    = 4.6F;
constexpr float LastLift     = 3.8F;
constexpr float DownLift     = -2.6F;
constexpr float DownFrom     = 350.0F;
constexpr float HardestPlace = 1800.0F;
constexpr float WeakerFrom   = 38.0F;
constexpr float KeepBehind   = 80.0F;

float mix(float from, float to, float part)
{
    return from + (to - from) * part;
}

flight::Settings planeSettings()
{
    flight::Settings settings;
    settings.thrust       = 0.0F;
    settings.drag         = 0.0055F;
    settings.maximumPitch = 32.0F;
    settings.response     = 4.0F;
    settings.stallSpeed   = 6.0F;
    return settings;
}

}  // namespace

namespace paper_pilot {

Rules::Rules() : _plane(planeSettings())
{
}

void Rules::start(std::uint32_t seed)
{
    _random = motion_game::Random(seed);
    for (float& hill : _hills) {
        hill = _random.between(0.0F, 6.28F);
    }
    _currents      = {};
    _next_current  = 0;
    _last_end      = 0.0F;
    _down_next     = false;
    _phase         = Phase::Ready;
    _phase_seconds = 0.0F;
    _time          = 0.0F;
    _lifted        = false;
    flight::State state;
    state.height = ground(0.0F) + HandHeight;
    _plane.start(state);
    for (std::size_t index = 0; index < CurrentCount; ++index) {
        addCurrent();
    }
}

void Rules::addCurrent()
{
    const float hard = std::min(1.0F, _last_end / HardestPlace);
    const float gap  = mix(FirstGap, LastGap, hard) * _random.between(0.85F, 1.15F);
    auto& current    = _currents[_next_current];
    _next_current    = (_next_current + 1) % CurrentCount;
    if (_down_next) {
        // In the middle of the gap, that goes on after it.
        current    = {_last_end + gap * 0.3F, gap * 0.3F, DownLift};
        _down_next = false;
        return;
    }
    const float width = mix(FirstWidth, LastWidth, hard);
    current           = {_last_end + gap, width, mix(FirstLift, LastLift, hard)};
    _last_end         = current.x + width;
    _down_next        = _last_end > DownFrom && _random.part() < 0.6F;
}

float Rules::ground(float x) const
{
    // Higher and higher.
    const float rough = 0.5F + 0.5F * std::clamp(x / HardestPlace, 0.0F, 1.0F);
    return 7.0F + rough * (3.5F * std::sin(x / 53.0F + _hills[0]) + 2.2F * std::sin(x / 23.0F + _hills[1]) +
                           0.8F * std::sin(x / 9.0F + _hills[2]));
}

float Rules::lift(float x, float height) const
{
    for (const auto& current : _currents) {
        if (x < current.x || x > current.x + current.width) {
            continue;
        }
        // Stronger in the middle, weaker high in the sky.
        const float side  = std::min(x - current.x, current.x + current.width - x) / (current.width * 0.3F);
        const float above = (HighestThermal - height) / (HighestThermal - WeakerFrom);
        return current.strength * std::clamp(side, 0.0F, 1.0F) *
               (current.strength > 0.0F ? std::clamp(above, 0.0F, 1.0F) : 1.0F);
    }
    return 0.0F;
}

int Rules::score() const
{
    return std::max(0, static_cast<int>(x()));
}

std::uint8_t Rules::step(float noseUp, float flick, float seconds)
{
    _phase_seconds += seconds;
    switch (_phase) {
        case Phase::Ready:
            if (flick > 0.0F) {
                const float part    = std::clamp((flick - WeakestFlick) / (StrongestFlick - WeakestFlick), 0.0F, 1.0F);
                flight::State state = _plane.state();
                state.speed         = mix(SlowThrow, FastThrow, part);
                _plane.start(state);
                _phase = Phase::Flying;
                return Thrown;
            }
            return NoEvent;
        case Phase::Landed:
            if (_phase_seconds >= LandedSeconds) {
                _phase = Phase::Over;
            }
            return NoEvent;
        case Phase::Over:
            return NoEvent;
        case Phase::Flying:
            break;
    }

    _time += seconds;
    std::uint8_t events = NoEvent;
    const float air     = lift(x(), height());
    const float slow    = std::max(0.0F, (SlowSpeed - _plane.state().speed) / 3.0F);
    const bool stalled  = _plane.state().stalled;
    _plane.step({0.0F, noseUp, 0.0F, false}, {0.0F, 0.0F, Sink + SlowSink * slow * slow + air}, seconds);
    if (air > 1.0F && !_lifted) {
        events |= Lifted;
    }
    _lifted = air > 0.1F;
    if (_plane.state().stalled && !stalled) {
        events |= Stall;
    }
    // The oldest is far behind: a new one takes its place.
    const auto& oldest = _currents[_next_current];
    if (oldest.x + oldest.width < x() - KeepBehind) {
        addCurrent();
    }
    const float floor = ground(x());
    if (height() <= floor) {
        flight::State state = _plane.state();
        state.height        = floor;
        _plane.start(state);
        _phase         = Phase::Landed;
        _phase_seconds = 0.0F;
        events |= Ground;
    } else if (_time >= LongestGame) {
        _phase = Phase::Over;
    }
    return events;
}

}  // namespace paper_pilot
