/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "motion_input.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Pi      = 3.14159265F;
constexpr float Radians = Pi / 180.0F;
constexpr float Degrees = 180.0F / Pi;

constexpr float LongestStep = 0.1F;
// The accelerometer corrects the gyroscope this slowly: shakes hardly change the tilt.
constexpr float UpCorrectionSeconds    = 0.35F;
constexpr float AngleCorrectionSeconds = 0.5F;
constexpr float TurnFilterSeconds      = 0.015F;

constexpr float TiltDeadZone = 1.5F;
constexpr float TurnDeadZone = 0.6F;

// Part of gravity along the screen.
constexpr float UprightFrom = 0.5F;
constexpr float FlatUnder   = 0.4F;

constexpr float CalibrationSeconds = 0.6F;
// Hands are never quite still: go on anyway.
constexpr float LongestCalibration = 4.0F;
constexpr float HeldRotation       = 25.0F;
constexpr float HeldAcceleration   = 0.25F;
// Lying on something. Only then the error of the gyroscope can be told from a movement.
constexpr float StillRotation     = 1.6F;
constexpr float StillAcceleration = 0.03F;
constexpr float LargestBias       = 3.0F;
// During play a slow and even turn must not be taken for an error.
constexpr float LargestBiasChange = 0.4F;

constexpr float FlickRate        = 300.0F;
constexpr float FlickEnd         = 0.85F;
constexpr float LongestFlickRise = 0.12F;
constexpr float FlickRest        = 0.35F;

float length(const motion::Vector& vector)
{
    return std::sqrt(vector.x * vector.x + vector.y * vector.y + vector.z * vector.z);
}

float wrap(float degrees)
{
    return degrees - 360.0F * std::round(degrees / 360.0F);
}

// Clockwise angle of the device while it is held upright.
float gravityAngle(const motion::Vector& up)
{
    return std::atan2(-up.x, -up.y) * Degrees;
}

}  // namespace

namespace motion {

Sample toPicture(const Sample& panel, int display_rotation)
{
    const auto turn = [display_rotation](const Vector& vector) -> Vector {
        switch (display_rotation & 3) {
            case 1:
                return {vector.y, -vector.x, vector.z};
            case 2:
                return {-vector.x, -vector.y, vector.z};
            case 3:
                return {-vector.y, vector.x, vector.z};
            default:
                return vector;
        }
    };
    return {turn(panel.acceleration), turn(panel.rotation)};
}

void MotionInput::setSensitivity(float sensitivity)
{
    _sensitivity = std::clamp(sensitivity, 0.25F, 4.0F);
}

void MotionInput::startCalibration()
{
    _calibrating         = true;
    _calibration_seconds = 0.0F;
    _window              = {};
    _flick               = Flick::None;
}

float MotionInput::calibrationProgress() const
{
    return _calibrating ? std::min(_window.seconds / CalibrationSeconds, 1.0F) : 1.0F;
}

void MotionInput::resetAngle()
{
    _angle          = 0.0F;
    _upright_offset = -gravityAngle(_up);
}

void MotionInput::update(const Sample& picture, float seconds)
{
    seconds = std::clamp(seconds, 0.0F, LongestStep);
    if (seconds <= 0.0F) {
        return;
    }
    const Vector rotation = {picture.rotation.x - _bias.x, picture.rotation.y - _bias.y, picture.rotation.z - _bias.z};
    updateUp(picture.acceleration, rotation, seconds);
    updateTilt();
    updateAngle(-rotation.z, seconds);
    updateFlick(rotation, seconds);
    updateStillness(picture, seconds);
}

void MotionInput::updateUp(const Vector& acceleration, const Vector& rotation, float seconds)
{
    const float force = length(acceleration);
    if (!_up_known) {
        if (force > 0.5F) {
            _up       = {acceleration.x / force, acceleration.y / force, acceleration.z / force};
            _up_known = true;
        }
        return;
    }

    // Something fixed in the room turns the other way for the device. The y axis points down, hence the signs.
    const float x    = rotation.x * Radians * seconds;
    const float y    = rotation.y * Radians * seconds;
    const float z    = rotation.z * Radians * seconds;
    const Vector old = _up;
    // Half a step ahead, to follow fast turns.
    const Vector middle = {old.x + (old.z * y - old.y * z) / 2.0F, old.y + (old.x * z - old.z * x) / 2.0F,
                           old.z + (old.y * x - old.x * y) / 2.0F};
    _up.x += middle.z * y - middle.y * z;
    _up.y += middle.x * z - middle.z * x;
    _up.z += middle.y * x - middle.x * y;

    if (force > 0.1F) {
        const float trust  = std::max(0.0F, 1.0F - std::abs(force - 1.0F) / 0.3F);
        const float amount = trust * seconds / (UpCorrectionSeconds + seconds);
        _up.x += (acceleration.x / force - _up.x) * amount;
        _up.y += (acceleration.y / force - _up.y) * amount;
        _up.z += (acceleration.z / force - _up.z) * amount;
    }
    const float size = length(_up);
    if (size < 0.001F) {
        _up_known = false;
        return;
    }
    _up = {_up.x / size, _up.y / size, _up.z / size};
}

void MotionInput::updateTilt()
{
    // Turns the calibrated position into a flat one, along the shortest way.
    const float cosine = std::max(_level.z, -0.98F);
    const float factor = 1.0F / (1.0F + cosine);
    const float along  = _up.x * _level.x + _up.y * _level.y;
    const float x      = _up.x - _level.x * (_up.z + along * factor);
    const float y      = _up.y - _level.y * (_up.z + along * factor);
    _tilt_x            = std::asin(std::clamp(-x, -1.0F, 1.0F)) * Degrees;
    _tilt_y            = std::asin(std::clamp(-y, -1.0F, 1.0F)) * Degrees;
}

void MotionInput::updateAngle(float rate, float seconds)
{
    _turn_rate += (rate - _turn_rate) * seconds / (TurnFilterSeconds + seconds);
    if (std::abs(rate) > TurnDeadZone) {
        _angle += rate * seconds;
    }

    const float along = std::hypot(_up.x, _up.y);
    if (_upright && along < FlatUnder) {
        _upright = false;
    } else if (!_upright && along > UprightFrom) {
        // The angle goes on from here: only later errors are corrected.
        _upright        = true;
        _upright_offset = _angle - gravityAngle(_up);
    }
    if (_upright) {
        const float error = wrap(gravityAngle(_up) + _upright_offset - _angle);
        _angle += error * seconds / (AngleCorrectionSeconds + seconds);
    }
}

void MotionInput::updateFlick(const Vector& rotation, float seconds)
{
    const float rate      = std::hypot(rotation.x, rotation.y);
    const float threshold = FlickRate / _sensitivity;
    _rest_seconds += seconds;
    if (!_flick_ready) {
        // The hand comes back after a flick: that is not another one.
        _flick_ready = _rest_seconds > FlickRest && rate < threshold * 0.4F;
        return;
    }
    if (_peak <= 0.0F && (rate < threshold || rate < std::abs(rotation.z) * 1.2F)) {
        return;
    }
    if (rate > _peak) {
        _peak      = rate;
        _peak_rate = rotation;
    }
    _peak_seconds += seconds;
    // As soon as the fastest moment is over.
    if (rate > _peak * FlickEnd && _peak_seconds < LongestFlickRise) {
        return;
    }
    if (!_calibrating) {
        if (std::abs(_peak_rate.x) >= std::abs(_peak_rate.y)) {
            _flick = _peak_rate.x > 0.0F ? Flick::Back : Flick::Forward;
        } else {
            _flick = _peak_rate.y > 0.0F ? Flick::Left : Flick::Right;
        }
        _flick_strength = _peak;
    }
    _peak         = 0.0F;
    _peak_seconds = 0.0F;
    _rest_seconds = 0.0F;
    _flick_ready  = false;
}

Flick MotionInput::takeFlick()
{
    const Flick flick = _flick;
    _flick            = Flick::None;
    return flick;
}

void MotionInput::updateStillness(const Sample& picture, float seconds)
{
    const std::array<float, 6> values = {picture.acceleration.x, picture.acceleration.y, picture.acceleration.z,
                                         picture.rotation.x,     picture.rotation.y,     picture.rotation.z};
    if (_window.count == 0) {
        _window.low  = values;
        _window.high = values;
    }
    float acceleration_range = 0.0F;
    float rotation_range     = 0.0F;
    for (std::size_t index = 0; index < values.size(); ++index) {
        _window.low[index]  = std::min(_window.low[index], values[index]);
        _window.high[index] = std::max(_window.high[index], values[index]);
        _window.sum[index] += values[index];
        float& range = index < 3 ? acceleration_range : rotation_range;
        range        = std::max(range, _window.high[index] - _window.low[index]);
    }
    ++_window.count;
    _window.seconds += seconds;
    _calibration_seconds += seconds;

    const bool too_long = _calibrating && _calibration_seconds >= LongestCalibration;
    if (!too_long && (rotation_range > HeldRotation || acceleration_range > HeldAcceleration)) {
        _window = {};
        return;
    }
    if (_window.seconds < CalibrationSeconds && !too_long) {
        return;
    }

    std::array<float, 6> mean{};
    for (std::size_t index = 0; index < mean.size(); ++index) {
        mean[index] = _window.sum[index] / static_cast<float>(_window.count);
    }
    if (rotation_range < StillRotation && acceleration_range < StillAcceleration) {
        const auto learn = [this](float value, float& bias) {
            if (std::abs(value) <= LargestBias && (_calibrating || std::abs(value - bias) <= LargestBiasChange)) {
                bias = value;
            }
        };
        learn(mean[3], _bias.x);
        learn(mean[4], _bias.y);
        learn(mean[5], _bias.z);
    }
    if (_calibrating) {
        const Vector average = {mean[0], mean[1], mean[2]};
        const float force    = length(average);
        if (!too_long && force > 0.5F) {
            _up       = {average.x / force, average.y / force, average.z / force};
            _up_known = true;
        }
        _level       = _up;
        _calibrating = false;
        _flick       = Flick::None;
        updateTilt();
        resetAngle();
    }
    _window = {};
}

float MotionInput::shape(float degrees) const
{
    const float size = std::max(0.0F, std::abs(degrees) - TiltDeadZone) * _sensitivity / (FullTilt - TiltDeadZone);
    return std::copysign(std::min(size, 1.0F), degrees);
}

float MotionInput::tiltX() const
{
    return shape(_tilt_x);
}

float MotionInput::tiltY() const
{
    return shape(_tilt_y);
}

}  // namespace motion
