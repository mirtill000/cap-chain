/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

// The processor rests while the display is off, so that the battery lasts longer.
namespace power_save {

bool enabled();
// False when it was not saved.
bool setEnabled(bool enabled);

}  // namespace power_save
