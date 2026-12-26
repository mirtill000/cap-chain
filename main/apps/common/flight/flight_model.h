/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

// Simple flight: easy to steer, with speed traded for height. Metres, seconds, degrees. No dependency on the hardware.
namespace flight {

struct Settings {
    float gravity = 9.8F;
    // Acceleration at full power, 0 for a glider.
    float thrust = 8.0F;
    // Deceleration for each (m/s)^2.
    float drag         = 0.0047F;
    float maximumBank  = 50.0F;
    float maximumPitch = 30.0F;
    // How fast the plane follows the controls, per second.
    float response = 3.5F;
    // 1 turns as a real plane.
    float turning = 1.5F;
    bool stalls   = true;
    // m/s.
    float stallSpeed = 14.0F;
    float flapDrag   = 0.0025F;
    float flapStall  = 0.8F;
};

struct Controls {
    // From -1 to 1, positive to the right.
    float roll = 0.0F;
    // From -1 to 1, positive with the nose up.
    float pitch = 0.0F;
    // From 0 to 1.
    float power = 0.0F;
    bool flaps  = false;
};

// Movement of the air. x to the east, y to the north, z up.
struct Air {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

struct State {
    float x       = 0.0F;
    float y       = 0.0F;
    float height  = 0.0F;
    float speed   = 0.0F;
    float heading = 0.0F;
    float bank    = 0.0F;
    float pitch   = 0.0F;
    // Upwards, with the wind.
    float climb  = 0.0F;
    bool stalled = false;
};

class FlightModel {
public:
    explicit FlightModel(const Settings& settings = {}) : _settings(settings)
    {
    }

    void start(const State& state)
    {
        _state = state;
    }
    void step(const Controls& controls, const Air& air, float seconds);
    const State& state() const
    {
        return _state;
    }
    float stallSpeed(bool flaps) const
    {
        return _settings.stallSpeed * (flaps ? _settings.flapStall : 1.0F);
    }

private:
    Settings _settings;
    State _state;
};

}  // namespace flight
