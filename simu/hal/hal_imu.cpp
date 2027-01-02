/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "simulated_motion.h"

#include <SDL.h>
#include <cstdlib>

namespace {

SimulatedMotion motion;
SimulatedMotion::Keys previous_keys;
std::uint32_t last_update = 0;
// The keyboard takes the place of the debugger from its first use.
bool keyboard_used  = false;
bool counting_steps = false;

}  // namespace

bool Hal::updateImuData()
{
    _busy_at           = millis();
    int count          = 0;
    const Uint8* state = SDL_GetKeyboardState(&count);
    const auto pressed = [state, count](SDL_Scancode code) { return code < count && state[code] != 0; };

    SimulatedMotion::Keys keys;
    keys.left             = pressed(SDL_SCANCODE_LEFT);
    keys.right            = pressed(SDL_SCANCODE_RIGHT);
    keys.away             = pressed(SDL_SCANCODE_UP);
    keys.near             = pressed(SDL_SCANCODE_DOWN);
    keys.counterclockwise = pressed(SDL_SCANCODE_Z);
    keys.clockwise        = pressed(SDL_SCANCODE_X);
    keys.flickForward     = pressed(SDL_SCANCODE_F);
    keys.flickBack        = pressed(SDL_SCANCODE_V);
    keys.stand            = pressed(SDL_SCANCODE_U);
    keys.level            = pressed(SDL_SCANCODE_C);

    const std::uint32_t now = millis();
    const float seconds     = static_cast<float>(now - last_update) / 1000.0F;
    last_update             = now;
    if (!keyboard_used && !keys.any()) {
        return true;
    }

    const SimulatedMotion::Keys held = keys;
    keys.flickForward                = held.flickForward && !previous_keys.flickForward;
    keys.flickBack                   = held.flickBack && !previous_keys.flickBack;
    keys.stand                       = held.stand && !previous_keys.stand;
    keys.level                       = held.level && !previous_keys.level;
    previous_keys                    = held;

    const auto output = motion.update(keys, keyboard_used ? seconds : 0.0F);
    keyboard_used     = true;
    _imu_data         = {output.acceleration[0], output.acceleration[1], output.acceleration[2],
                         output.rotation[0],     output.rotation[1],     output.rotation[2]};
    return true;
}

bool Hal::setStepCounting(bool enabled)
{
    counting_steps = enabled;
    return true;
}

// As many as CHAIN_CAPTAIN_SIMU_STEPS tells, all at once.
std::optional<std::uint32_t> Hal::stepCount()
{
    if (!counting_steps) {
        return std::nullopt;
    }
    const char* const steps = std::getenv("CHAIN_CAPTAIN_SIMU_STEPS");
    return steps != nullptr ? static_cast<std::uint32_t>(std::strtoul(steps, nullptr, 10)) : 0U;
}
