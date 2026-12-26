/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <functional>
#include <hal/hal.h>
#include <string>
#include <string_view>

// Infrared files of Flipper Zero.
namespace remotes {

struct IrFileResult {
    // False when the text is not one of these files.
    bool valid = false;
    // Signals of protocols that are not known, damaged, or too long.
    int skipped = 0;
};

// Calls the function with each signal that can be used. Reading ends when it returns false.
IrFileResult readIrFile(std::string_view text,
                        const std::function<bool(std::string_view name, IrRawSignal signal)>& onSignal);

std::string irFileHeader();
// NEC and Samsung commands are written as such, the rest with all durations.
std::string irFileSignal(std::string_view name, const IrRawSignal& signal);

// A name that fits in the list of buttons.
std::string shortName(std::string_view text, std::string_view fallback);

}  // namespace remotes
