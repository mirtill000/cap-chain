/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <hal/hal.h>
#include <string>

namespace common {

// Empty when Bluetooth has started.
std::string bleProblem(BleStart result);
std::string bleAddress(const BleDevice& device);
// The announced name, or the end of the address.
std::string bleName(const BleDevice& device);

}  // namespace common
