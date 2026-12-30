/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/link/link_session.h>

// The only file of the games for two that says on which device they are.
namespace duo {

inline constexpr Device ThisDevice = Device::Captain;
inline constexpr bool HasMotor     = false;

}  // namespace duo
