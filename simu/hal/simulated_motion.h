/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>

// The movements made with the keyboard, turned into what the sensor of the device would measure.
class SimulatedMotion {
public:
    struct Keys {
        // Lowers one side while held.
        bool left  = false;
        bool right = false;
        bool away  = false;
        bool near  = false;
        // Turns the device while held.
        bool clockwise        = false;
        bool counterclockwise = false;
        // Once for each press.
        bool flickForward = false;
        bool flickBack    = false;
        // Changes between flat and held upright.
        bool stand = false;
        bool level = false;

        bool any() const
        {
            return left || right || away || near || clockwise || counterclockwise || flickForward || flickBack ||
                   stand || level;
        }
    };

    struct Output {
        std::array<float, 3> acceleration{};
        std::array<float, 3> rotation{};
    };

    // Axes of the panel, with the signs of the firmware.
    Output update(const Keys& keys, float seconds);

private:
    using Matrix = std::array<std::array<float, 3>, 3>;

    Matrix attitude() const;
    void advance(float seconds);

    Keys _keys;
    bool _standing       = false;
    float _stand         = 0.0F;
    float _right         = 0.0F;
    float _near          = 0.0F;
    float _turn          = 0.0F;
    float _turn_rate     = 0.0F;
    float _flick_seconds = 1.0F;
    float _flick_sign    = 1.0F;
};
