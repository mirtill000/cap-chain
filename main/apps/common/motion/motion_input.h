/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>

// Movements of the device, from the accelerometer and the gyroscope. No dependency on the hardware.
namespace motion {

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

// Axes of the picture as it is read: x to the right, y down, z out of the screen towards the player.
// Acceleration in g is the force that holds the device: it points up, to the higher side.
// Rotation in degrees per second follows the right hand around each axis, so that turning the device clockwise, seen by
// the player, makes z negative.
struct Sample {
    Vector acceleration;
    Vector rotation;
};

// From the axes of the panel to those of the picture, for the rotation chosen in Settings (0 to 3, clockwise).
Sample toPicture(const Sample& panel, int display_rotation);

enum class Flick : std::uint8_t {
    None,
    // The upper side goes away from the player, or comes nearer.
    Forward,
    Back,
    // The left or the right side goes down.
    Left,
    Right,
};

class MotionInput {
public:
    static constexpr float FullTilt = 25.0F;

    // 1 is normal. A higher value needs less tilt and a weaker flick. The turning angle always is the real one.
    void setSensitivity(float sensitivity);

    // Learns the position held now as level. Ends by itself once the device is held still.
    void startCalibration();
    bool calibrating() const
    {
        return _calibrating;
    }
    // From 0 to 1.
    float calibrationProgress() const;

    void update(const Sample& picture, float seconds);

    // From -1 to 1, without the dead zone. Positive when the right side, or the side nearer to the player, is lower.
    float tiltX() const;
    float tiltY() const;
    // Degrees from the calibrated position.
    float tiltDegreesX() const
    {
        return _tilt_x;
    }
    float tiltDegreesY() const
    {
        return _tilt_y;
    }

    // Degrees, positive clockwise. Goes on after a whole turn.
    float angle() const
    {
        return _angle;
    }
    // Degrees per second, positive clockwise.
    float turnRate() const
    {
        return _turn_rate;
    }
    // To be called at the start of each round: nothing corrects the angle while the device lies flat.
    void resetAngle();
    // Gravity corrects the angle.
    bool upright() const
    {
        return _upright;
    }

    // Each flick is returned once.
    Flick takeFlick();
    // Degrees per second of the last flick.
    float flickStrength() const
    {
        return _flick_strength;
    }

    // Direction of the force of gravity, reversed: it points up.
    const Vector& up() const
    {
        return _up;
    }

private:
    // Smallest and largest values of a stretch of time, to know whether the device is still.
    struct Window {
        std::array<float, 6> low{};
        std::array<float, 6> high{};
        std::array<float, 6> sum{};
        float seconds = 0.0F;
        int count     = 0;
    };

    void updateUp(const Vector& acceleration, const Vector& rotation, float seconds);
    void updateTilt();
    void updateAngle(float rate, float seconds);
    void updateFlick(const Vector& rotation, float seconds);
    void updateStillness(const Sample& picture, float seconds);
    float shape(float degrees) const;

    float _sensitivity = 1.0F;
    Window _window;
    bool _calibrating          = false;
    float _calibration_seconds = 0.0F;
    Vector _bias;
    Vector _up{0.0F, 0.0F, 1.0F};
    bool _up_known = false;
    Vector _level{0.0F, 0.0F, 1.0F};
    float _tilt_x         = 0.0F;
    float _tilt_y         = 0.0F;
    float _angle          = 0.0F;
    float _turn_rate      = 0.0F;
    bool _upright         = false;
    float _upright_offset = 0.0F;
    Flick _flick          = Flick::None;
    float _flick_strength = 0.0F;
    // While a flick grows.
    float _peak         = 0.0F;
    Vector _peak_rate   = {};
    float _peak_seconds = 0.0F;
    float _rest_seconds = 0.0F;
    bool _flick_ready   = true;
};

}  // namespace motion
