/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace power_save {

enum class Step : std::uint8_t {
    None,
    // Back to the launcher, in the dark.
    LeaveApp,
    PowerOff,
};

// What to do with a device that was put down on battery and forgotten.
class Standby {
public:
    // An app that was left with the radio on would empty the battery in a few hours.
    static constexpr std::uint32_t RadioMs = 10 * 60 * 1000;

    struct State {
        bool dark      = false;
        bool onBattery = false;
        // The app works in the dark, such as a guard.
        bool kept    = false;
        bool appOpen = false;
        bool radioOn = false;
        // An alarm or a timer would be lost by turning off.
        bool awaited = false;
        // Zero never turns off.
        std::uint32_t powerOffMs = 0;
    };

    Step update(std::uint32_t now, const State& state)
    {
        if (!state.dark || !state.onBattery || state.kept) {
            _since = now;
            return Step::None;
        }
        const std::uint32_t elapsed = now - _since;
        if (state.powerOffMs != 0 && elapsed >= state.powerOffMs && !state.awaited) {
            // The app saves its things when it closes.
            return state.appOpen ? Step::LeaveApp : Step::PowerOff;
        }
        return state.appOpen && state.radioOn && elapsed >= RadioMs ? Step::LeaveApp : Step::None;
    }
    // Starts counting again.
    void restart(std::uint32_t now)
    {
        _since = now;
    }

private:
    std::uint32_t _since = 0;
};

}  // namespace power_save
