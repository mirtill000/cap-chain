/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "guard_rules.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace motion_guard {

namespace {

// Difference from the force at rest, in g. 0.1 is also a turn of six degrees.
constexpr std::array<float, 3> Limits = {0.30F, 0.12F, 0.05F};
// One reading alone may be wrong.
constexpr int NeededReadings = 2;
// The sensor drifts with the temperature. Slower than any hand.
constexpr float FollowRate = 0.02F;

void follow(motion::Vector& value, const motion::Vector& target, float part)
{
    value.x += (target.x - value.x) * part;
    value.y += (target.y - value.y) * part;
    value.z += (target.z - value.z) * part;
}

}  // namespace

const char* nameOf(Alertness alertness)
{
    switch (alertness) {
        case Alertness::Low:
            return "Low";
        case Alertness::High:
            return "High";
        default:
            return "Normal";
    }
}

void Guard::arm(Alertness alertness)
{
    _alertness = alertness;
    _state     = State::Arming;
    _time      = 0.0F;
    _rest      = {};
    _suspects  = 0;
    _alarms    = 0;
}

int Guard::secondsToArm() const
{
    return _state == State::Arming ? std::max(1, static_cast<int>(std::ceil(ArmingSeconds - _time))) : 0;
}

bool Guard::moved(const motion::Vector& force)
{
    const float x     = force.x - _rest.x;
    const float y     = force.y - _rest.y;
    const float z     = force.z - _rest.z;
    const float limit = Limits[static_cast<std::size_t>(_alertness)];
    _suspects         = x * x + y * y + z * z > limit * limit ? _suspects + 1 : 0;
    return _suspects >= NeededReadings;
}

void Guard::step(const motion::Vector& force, float seconds)
{
    _time += seconds;
    switch (_state) {
        case State::Arming:
            // The mean of about the last half second.
            follow(_rest, force, std::min(1.0F, seconds * 4.0F));
            if (_time >= ArmingSeconds) {
                _state = State::Armed;
                _time  = 0.0F;
            }
            break;
        case State::Armed:
            if (moved(force)) {
                _state    = State::Alarm;
                _time     = 0.0F;
                _suspects = 0;
                ++_alarms;
            } else if (_suspects == 0) {
                follow(_rest, force, std::min(1.0F, seconds * FollowRate));
            }
            break;
        case State::Alarm:
            follow(_rest, force, std::min(1.0F, seconds * 4.0F));
            // Whoever took it is still moving it: go on. Otherwise watch the new place.
            if (_time >= AlarmSeconds) {
                _state = State::Armed;
                _time  = 0.0F;
            }
            break;
        default:
            break;
    }
}

}  // namespace motion_guard
