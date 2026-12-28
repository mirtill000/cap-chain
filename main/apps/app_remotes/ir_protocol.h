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

// False for protocols that are not known, and for values that do not fit. RC5 and RC6 have a bit that changes at each
// press: two equal ones in a row are a button that is held.
bool encodeMessage(const IrMessage& message, IrRawSignal& signal, bool toggle = false);

}  // namespace remotes
