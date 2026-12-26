/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>

namespace common {

// What the user agreed to do on a network. Each one is asked separately.
enum class NetworkUse : std::uint8_t {
    FindDevices,
    CheckPorts,
};

bool isNetworkApproved(const std::string& name, NetworkUse use = NetworkUse::FindDevices);
bool approveNetwork(const std::string& name, NetworkUse use = NetworkUse::FindDevices);

}  // namespace common
