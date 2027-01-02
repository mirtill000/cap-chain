/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pet_home.h"

#include <cstdint>

// The steps of who carries the device. The motion sensor counts them, and here they are read from time to time and
// given to the pet, once there is one.
namespace pet {

// What the pet has, always the same one for everybody.
Home& home();
bool saveHome();
// The day of the clock, or -1 without one.
std::int64_t today();

bool stepsEnabled();
// False when it was not saved.
bool setStepsEnabled(bool enabled);

// Reads the sensor now: before turning off, or for who shows them.
void countSteps();
// Called by the main loop.
void updateSteps(std::uint32_t now);

}  // namespace pet
