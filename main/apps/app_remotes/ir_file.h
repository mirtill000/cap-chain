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

// Calls the function with the name of each signal and the lines that describe it, still to be read. The lines are part
// of the text. Reading ends when it returns false. Returns whether the text is one of these files.
bool indexIrFile(std::string_view text,
                 const std::function<bool(std::string_view name, std::string_view lines)>& onSignal);
// False for signals of protocols that are not known, damaged, or too long.
bool readIrSignal(std::string_view lines, IrRawSignal& signal);

// Calls the function with each signal that can be used. Reading ends when it returns false.
IrFileResult readIrFile(std::string_view text,
                        const std::function<bool(std::string_view name, IrRawSignal signal)>& onSignal);

std::string irFileHeader();
// The messages of known protocols are written as such, the rest with all durations.
std::string irFileSignal(std::string_view name, const IrRawSignal& signal);

// A name that fits in the list of buttons.
std::string shortName(std::string_view text, std::string_view fallback);

}  // namespace remotes
