/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "motion_input.h"

#include <array>
#include <cstddef>

namespace motion {

// Asks for four movements and compares accelerometer and gyroscope, to find reversed or swapped axes and wrong units.
class AxisCheck {
public:
    enum class Step : std::uint8_t {
        Flat,
        RaiseRight,
        RaiseNear,
        TurnClockwise,
        Done,
    };

    struct Result {
        bool done = false;
        bool good = false;
        // Flat: g along z. Raise: degrees seen by the accelerometer. Turn: degrees seen by the gyroscope.
        float value = 0.0F;
        // Raise only: degrees seen by the gyroscope, and by the accelerometer on the other axis.
        float gyroscope = 0.0F;
        float other     = 0.0F;
    };

    void start();
    void update(const Sample& picture, float seconds);

    Step step() const
    {
        return _step;
    }
    // Before each movement the device goes back to the table.
    bool waitingForFlat() const
    {
        return _waiting;
    }
    const std::array<Result, 4>& results() const
    {
        return _results;
    }
    bool good() const;

private:
    void finish(const Result& result);

    Step _step    = Step::Flat;
    bool _waiting = true;
    // Rotation while the device lay on the table.
    Vector _bias;
    Vector _turned;
    Vector _sum;
    Vector _rotation_sum;
    int _count           = 0;
    float _still_seconds = 0.0F;
    std::array<Result, 4> _results{};
};

}  // namespace motion
