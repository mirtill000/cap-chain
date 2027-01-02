/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "main_loop.h"

#include <apps/app_alarms/alarm_service.h>
#include <apps/app_pet/pet_steps.h>
#include <apps/common/frame_log/frame_log.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>
#include <mooncake.h>

namespace main_loop {

void update()
{
    bool ringing = false;
    {
        const frame_log::Timed timed(frame_log::Part::Clock);
        ringing = alarms::service().update(GetHAL().millis());
    }
    if (!ringing) {
        mooncake::GetMooncake().update();
    }
    screen_off::update(GetHAL().millis());
    {
        const frame_log::Timed timed(frame_log::Part::Sensor);
        pet::updateSteps(GetHAL().millis());
    }
    const frame_log::Timed timed(frame_log::Part::Power);
    power_save::update(GetHAL().millis());
}

}  // namespace main_loop
