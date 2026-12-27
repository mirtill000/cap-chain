/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>

// Only the devices of the connected network can be checked, and at most 254 of them. Addresses are in host order.
namespace neighbour {

std::uint32_t hostOrder(const std::array<std::uint8_t, 4>& address);
bool contains(std::uint32_t address);

}  // namespace neighbour
