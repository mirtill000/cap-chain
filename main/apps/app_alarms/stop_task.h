/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_rules.h"

#include <apps/common/motion/motion_input.h>

namespace alarms {

// What to do with the device to stop an alarm. Nothing here needs the device.
class StopTask {
public:
    explicit StopTask(StopWith kind) : _kind(kind)
    {
    }

    // The two vectors are those of motion::MotionInput, in g.
    void step(const motion::Vector& up, const motion::Vector& acceleration, float seconds);

    // From 0 to 1.
    float progress() const;
    bool done() const
    {
        return progress() >= 1.0F;
    }
    // What to do now.
    const char* hint() const;

private:
    StopWith _kind;
    int _shakes      = 0;
    float _pause     = 0.0F;
    bool _stood      = false;
    float _level_for = 0.0F;
};

}  // namespace alarms
