/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "ir_protocol.h"

#include <hal/hal.h>
#include <optional>

namespace remotes {

// The message of a known protocol, when the signal is that message and nothing else.
std::optional<IrMessage> onlyMessage(const IrRawSignal& signal);
// A known message is built again: exact lengths, without what the receiver changed, and the carrier of its protocol.
// The others leave as they were copied. The files do not change.
IrRawSignal cleanSignal(IrRawSignal signal, bool toggle);

}  // namespace remotes
