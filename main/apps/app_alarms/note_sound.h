/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <vector>

// Quick Notes keeps its notes in memory only. Those with a reminder have a copy on the file system, which is still
// there after the device was off. Both take a while: use them away from the main loop.
namespace alarms {

bool saveNote(int note, std::uint32_t sampleRate);
// In parts: a whole note does not always fit in memory. False at the end.
inline constexpr std::uint32_t NoteBlocks = 32;
bool loadNote(int note, std::uint32_t first_block, std::vector<std::int16_t>& samples);

}  // namespace alarms
