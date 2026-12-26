/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>

namespace common {

// Networks on which the user agreed to look for other devices.
bool isNetworkApproved(const std::string& name);
bool approveNetwork(const std::string& name);

}  // namespace common
