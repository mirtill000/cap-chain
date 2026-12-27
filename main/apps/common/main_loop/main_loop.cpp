/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "main_loop.h"

#include <apps/app_alarms/alarm_service.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>
#include <mooncake.h>

namespace main_loop {

void update()
{
    if (!alarms::service().update(GetHAL().millis())) {
        mooncake::GetMooncake().update();
    }
    screen_off::update(GetHAL().millis());
    power_save::update(GetHAL().millis());
}

}  // namespace main_loop
