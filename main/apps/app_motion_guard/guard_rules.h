/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion/motion_input.h>
#include <cstdint>

// Whether someone moves the device. No dependency on the hardware.
namespace motion_guard {

enum class Alertness : std::uint8_t {
    // For a table that people touch.
    Low,
    Normal,
    High,
    Count,
};

const char* nameOf(Alertness alertness);

enum class State : std::uint8_t {
    Off,
    // Time to put it down.
    Arming,
    Armed,
    Alarm,
};

class Guard {
public:
    static constexpr float ArmingSeconds = 5.0F;
    static constexpr float AlarmSeconds  = 30.0F;

    void arm(Alertness alertness);
    void disarm()
    {
        _state = State::Off;
    }
    // The force in g, with the weight. Any time between two calls is fine.
    void step(const motion::Vector& force, float seconds);

    State state() const
    {
        return _state;
    }
    int secondsToArm() const;
    // How many alarms since it was armed.
    int alarms() const
    {
        return _alarms;
    }

private:
    bool moved(const motion::Vector& force);

    State _state         = State::Off;
    Alertness _alertness = Alertness::Normal;
    // Since the state began.
    float _time = 0.0F;
    // How it was put down, slowly followed.
    motion::Vector _rest;
    int _suspects = 0;
    int _alarms   = 0;
};

}  // namespace motion_guard
