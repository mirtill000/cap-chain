/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <hal/hal.h>
#include <string>

namespace common {

std::string addressText(const LanDevice& device);
// Empty when the device does not tell.
std::string kindOf(const LanDevice& device);
std::string titleOf(const LanDevice& device);

}  // namespace common
