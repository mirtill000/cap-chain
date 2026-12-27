/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "stop_task.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int NeededShakes = 16;
// Beyond the weight, in g. A tap on the table is one shake at most.
constexpr float ShakeForce   = 0.7F;
constexpr float ShakePause   = 0.12F;
constexpr float LevelSeconds = 8.0F;
// Cosines of the angle from the flat position.
constexpr float Standing = 0.5F;
constexpr float Level    = 0.985F;

}  // namespace

namespace alarms {

void StopTask::step(const motion::Vector& up, const motion::Vector& acceleration, float seconds)
{
    if (_kind == StopWith::Shake) {
        _pause            = std::max(0.0F, _pause - seconds);
        const float force = std::sqrt(acceleration.x * acceleration.x + acceleration.y * acceleration.y +
                                      acceleration.z * acceleration.z);
        // Exactly zero is a sensor without data.
        if (force > 0.0F && _pause <= 0.0F && std::abs(force - 1.0F) >= ShakeForce) {
            _shakes = std::min(_shakes + 1, NeededShakes);
            _pause  = ShakePause;
        }
        return;
    }
    // On a table it is already level: it must be lifted first.
    if (!_stood) {
        _stood = std::abs(up.z) < Standing;
        return;
    }
    if (up.z >= Level) {
        _level_for = std::min(_level_for + seconds, LevelSeconds);
    } else if (!done()) {
        _level_for = std::max(0.0F, _level_for - seconds);
    }
}

float StopTask::progress() const
{
    switch (_kind) {
        case StopWith::Shake:
            return static_cast<float>(_shakes) / static_cast<float>(NeededShakes);
        case StopWith::Level:
            return _level_for / LevelSeconds;
        default:
            return 0.0F;
    }
}

const char* StopTask::hint() const
{
    if (_kind == StopWith::Shake) {
        return "Shake to stop";
    }
    return _stood ? "Now keep it level" : "Stand it up";
}

}  // namespace alarms
