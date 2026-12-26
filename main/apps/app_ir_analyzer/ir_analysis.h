/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_remotes/ir_protocol.h>
#include <cstdint>
#include <hal/hal.h>
#include <optional>
#include <vector>

// What a received infrared signal is made of. The carrier is not known: the receiver removes it.
namespace ir_analyzer {

struct Analysis {
    // Only when the message, sent again, gives the same signal.
    std::optional<remotes::IrMessage> message;
    // A remote that keeps sending while a button is held sends this in place of the message.
    bool repeat = false;
    // The same message sent more than once, or parts separated by a pause.
    int frames            = 0;
    std::uint32_t totalUs = 0;
    // First mark and first space.
    std::uint32_t leadMark  = 0;
    std::uint32_t leadSpace = 0;
    // Usual lengths of the others, the shortest first. At most three.
    std::vector<std::uint32_t> marks;
    std::vector<std::uint32_t> spaces;
};

Analysis analyze(const IrRawSignal& signal);

}  // namespace ir_analyzer
