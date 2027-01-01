/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace gfx {

// Two pixels at a time.
inline void fillRow(std::uint16_t* to, int count, std::uint16_t pixel)
{
    if (count <= 0) {
        return;
    }
    if ((reinterpret_cast<std::uintptr_t>(to) & 2U) != 0) {
        *to++ = pixel;
        --count;
    }
    const std::uint32_t pair = pixel | static_cast<std::uint32_t>(pixel) << 16U;
    // The pixels of a picture may be written as words.
    typedef std::uint32_t __attribute__((may_alias)) Word;
    auto* words = reinterpret_cast<Word*>(to);
    for (int left = count >> 3; left > 0; --left) {
        words[0] = pair;
        words[1] = pair;
        words[2] = pair;
        words[3] = pair;
        words += 4;
    }
    for (int left = count >> 1 & 3; left > 0; --left) {
        *words++ = pair;
    }
    if ((count & 1) != 0) {
        *reinterpret_cast<std::uint16_t*>(words) = pixel;
    }
}

}  // namespace gfx
