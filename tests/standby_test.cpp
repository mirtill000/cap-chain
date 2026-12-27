/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/power_save/standby.h>

int main()
{
    using power_save::Standby;
    using power_save::Step;
    constexpr std::uint32_t Hour = 60 * 60 * 1000;

    Standby standby;
    Standby::State state;
    state.powerOffMs = Hour;
    // The display is on.
    CHECK(standby.update(5 * Hour, state) == Step::None);
    state.dark = true;
    // On USB.
    CHECK(standby.update(6 * Hour, state) == Step::None);
    state.onBattery = true;
    CHECK(standby.update(7 * Hour - 1, state) == Step::None);
    CHECK(standby.update(7 * Hour, state) == Step::PowerOff);
    // Later, if it stays on.
    standby.restart(7 * Hour);
    CHECK(standby.update(7 * Hour + 1, state) == Step::None);
    CHECK(standby.update(8 * Hour, state) == Step::PowerOff);
    // An alarm waits.
    state.awaited = true;
    CHECK(standby.update(9 * Hour, state) == Step::None);
    state.awaited = false;
    // An app closes first.
    state.appOpen = true;
    CHECK(standby.update(9 * Hour, state) == Step::LeaveApp);
    // A guard goes on, and the time starts again after it.
    state.kept = true;
    CHECK(standby.update(10 * Hour, state) == Step::None);
    state.kept = false;
    CHECK(standby.update(10 * Hour + 1, state) == Step::None);
    // The radio was left on, also with an alarm and without the power off.
    state.radioOn    = true;
    state.awaited    = true;
    state.powerOffMs = 0;
    CHECK(standby.update(10 * Hour + Standby::RadioMs - 1, state) == Step::None);
    CHECK(standby.update(10 * Hour + Standby::RadioMs, state) == Step::LeaveApp);
    state.appOpen = false;
    CHECK(standby.update(20 * Hour, state) == Step::None);
    // The clock goes back to zero after 49 days.
    state            = {};
    state.powerOffMs = Hour;
    CHECK(standby.update(0xFFFFFF00U, state) == Step::None);
    state.dark = state.onBattery = true;
    CHECK(standby.update(0x00000100U, state) == Step::None);
    CHECK(standby.update(Hour, state) == Step::PowerOff);
    return finish();
}
