/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "motion_sensor.h"

#include <hal/hal.h>
#include <string>

namespace {

constexpr char SavedKey[] = "motion_sens";
constexpr char PitchKey[] = "motion_pitch";

constexpr std::uint32_t LostMs = 500;

}  // namespace

namespace motion {

Sensitivity loadSensitivity()
{
    const std::string saved = GetHAL().loadAppText(SavedKey);
    if (saved == "low") {
        return Sensitivity::Low;
    }
    return saved == "high" ? Sensitivity::High : Sensitivity::Normal;
}

bool saveSensitivity(Sensitivity sensitivity)
{
    const char* text = "normal";
    if (sensitivity == Sensitivity::Low) {
        text = "low";
    } else if (sensitivity == Sensitivity::High) {
        text = "high";
    }
    return GetHAL().saveAppText(SavedKey, text);
}

float sensitivityFactor(Sensitivity sensitivity)
{
    switch (sensitivity) {
        case Sensitivity::Low:
            return 0.7F;
        case Sensitivity::High:
            return 1.4F;
        default:
            return 1.0F;
    }
}

bool loadInvertedPitch()
{
    return GetHAL().loadAppText(PitchKey) == "inverted";
}

bool saveInvertedPitch(bool inverted)
{
    return GetHAL().saveAppText(PitchKey, inverted ? "inverted" : "normal");
}

void MotionSensor::start()
{
    _input = {};
    _input.setSensitivity(sensitivityFactor(loadSensitivity()));
    _input.startCalibration();
    _last_read = GetHAL().millis();
}

bool MotionSensor::update()
{
    const std::uint32_t now = GetHAL().millis();
    if (now == _last_read) {
        return true;
    }
    if (!GetHAL().updateImuData()) {
        // One lost reading is not the end of a game.
        _seconds = 0.0F;
        return now - _last_read < LostMs;
    }
    const auto& imu = GetHAL().getImuData();
    _sample         = toPicture({{imu.accelX, imu.accelY, imu.accelZ}, {imu.gyroX, imu.gyroY, imu.gyroZ}},
                                GetHAL().getDisplayRotation());
    _seconds        = static_cast<float>(now - _last_read) / 1000.0F;
    _last_read      = now;
    _input.update(_sample, _seconds);
    return true;
}

}  // namespace motion
