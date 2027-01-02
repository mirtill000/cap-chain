/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// Something that is noticed without looking at the picture: the light here, the motor on a device that has one. The
// game apps turn it off in time.
namespace duo::feel {

// From 0 to 1.
void pulse(float strength);
// To be called at each turn of the loop.
void update(std::uint32_t now);
void stop();

}  // namespace duo::feel
