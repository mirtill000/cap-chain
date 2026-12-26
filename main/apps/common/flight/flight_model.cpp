/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "flight_model.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians       = 3.14159265F / 180.0F;
constexpr float SlowestSpeed  = 3.0F;
constexpr float StallPitch    = -22.0F;
constexpr float StallSink     = 4.0F;
constexpr float StallRecovery = 1.2F;
constexpr float StallControl  = 0.3F;
constexpr float SlowestTurn   = 8.0F;

}  // namespace

namespace flight {

void FlightModel::step(const Controls& controls, const Air& air, float seconds)
{
    const float stall_speed = stallSpeed(controls.flaps);
    if (_settings.stalls) {
        if (_state.speed < stall_speed) {
            _state.stalled = true;
        } else if (_state.speed > stall_speed * StallRecovery) {
            _state.stalled = false;
        }
    }

    const float roll   = std::clamp(controls.roll, -1.0F, 1.0F) * (_state.stalled ? StallControl : 1.0F);
    const float pitch  = _state.stalled ? StallPitch : std::clamp(controls.pitch, -1.0F, 1.0F) * _settings.maximumPitch;
    const float follow = std::min(1.0F, _settings.response * seconds);
    _state.bank += (roll * _settings.maximumBank - _state.bank) * follow;
    _state.pitch += (pitch - _state.pitch) * follow;

    const float climb_sine   = std::sin(_state.pitch * Radians);
    const float climb_cosine = std::cos(_state.pitch * Radians);
    const float drag         = _settings.drag + (controls.flaps ? _settings.flapDrag : 0.0F);
    const float acceleration = _settings.thrust * std::clamp(controls.power, 0.0F, 1.0F) -
                               drag * _state.speed * _state.speed - _settings.gravity * climb_sine;
    _state.speed = std::max(SlowestSpeed, _state.speed + acceleration * seconds);

    const float turn =
        _settings.turning * _settings.gravity * std::tan(_state.bank * Radians) / std::max(_state.speed, SlowestTurn);
    _state.heading += turn / Radians * seconds;
    _state.heading -= 360.0F * std::floor(_state.heading / 360.0F);

    const float ahead = _state.speed * climb_cosine;
    _state.climb      = _state.speed * climb_sine + air.z - (_state.stalled ? StallSink : 0.0F);
    _state.x += (ahead * std::sin(_state.heading * Radians) + air.x) * seconds;
    _state.y += (ahead * std::cos(_state.heading * Radians) + air.y) * seconds;
    _state.height += _state.climb * seconds;
}

}  // namespace flight
