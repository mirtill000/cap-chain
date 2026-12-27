/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "angle.h"

#include <M5GFX.h>
#include <hal/hal.h>

namespace view {

// A protractor: the angle from a position chosen with OK.
class AngleView {
public:
    void setImuData(const ImuData& data)
    {
        _meter.update({data.accelX, data.accelY, data.accelZ});
    }
    void setZero()
    {
        _meter.setZero();
    }
    void draw(lgfx::LGFX_Sprite& canvas) const;

private:
    AngleMeter _meter;
};

}  // namespace view
