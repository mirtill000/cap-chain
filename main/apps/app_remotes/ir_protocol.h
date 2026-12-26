/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <hal/hal.h>
#include <string>
#include <string_view>

namespace remotes {

// A command as written in the files of Flipper Zero.
struct IrMessage {
    std::string protocol;
    std::uint32_t address = 0;
    std::uint32_t command = 0;
};

// False for protocols that are not known, and for values that do not fit.
bool encodeMessage(const IrMessage& message, IrRawSignal& signal);
// Only recognizes single frames whose encoding gives the same command back: NEC, NECext and Samsung32.
bool decodeMessage(const IrRawSignal& signal, IrMessage& message);

}  // namespace remotes
