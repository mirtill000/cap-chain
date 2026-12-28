/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "clean_signal.h"

#include <apps/app_ir_analyzer/ir_analysis.h>

namespace remotes {

std::optional<IrMessage> onlyMessage(const IrRawSignal& signal)
{
    const auto analysis = ir_analyzer::analyze(signal);
    if (!analysis.message || analysis.frames == 1) {
        return analysis.message;
    }
    // Some protocols send it twice. What else follows would be lost.
    IrRawSignal same;
    if (!encodeMessage(*analysis.message, same) || same.pulses.size() != signal.pulses.size() ||
        ir_analyzer::analyze(same).frames != analysis.frames) {
        return std::nullopt;
    }
    return analysis.message;
}

IrRawSignal cleanSignal(IrRawSignal signal, bool toggle)
{
    IrRawSignal clean;
    const auto message = onlyMessage(signal);
    return message && encodeMessage(*message, clean, toggle) ? clean : signal;
}

}  // namespace remotes
