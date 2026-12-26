/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "motion_input.h"

#include <cstdint>

namespace motion {

enum class Sensitivity : std::uint8_t {
    Low,
    Normal,
    High,
};

// The same for all games, kept in NVS.
Sensitivity loadSensitivity();
bool saveSensitivity(Sensitivity sensitivity);
float sensitivityFactor(Sensitivity sensitivity);

// For the games with a plane: the nose goes down when the near side is lowered.
bool loadInvertedPitch();
bool saveInvertedPitch(bool inverted);

// Feeds MotionInput with the sensor of the device.
class MotionSensor {
public:
    void start();
    // To be called once for each frame. False when the sensor has not answered for a while.
    bool update();

    const MotionInput& input() const
    {
        return _input;
    }
    MotionInput& input()
    {
        return _input;
    }
    const Sample& sample() const
    {
        return _sample;
    }
    // Between the last two readings.
    float seconds() const
    {
        return _seconds;
    }

private:
    MotionInput _input;
    Sample _sample;
    std::uint32_t _last_read = 0;
    float _seconds           = 0.0F;
};

}  // namespace motion
