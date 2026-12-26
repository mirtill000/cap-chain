/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <string>
#include <string_view>
#include <vector>

namespace voice_memos {

inline constexpr int MaximumMemos = 99;

struct Memo {
    int number            = 0;
    std::uint32_t seconds = 0;
    // Empty when the clock was not set.
    std::string date;
};

std::string memoPath(int number);
// Newest first.
std::vector<Memo> listMemos();
// The number after the highest one, 0 when there is none left.
int nextNumber(const std::vector<Memo>& memos);
bool saveMemo(const audio::AdpcmClip& clip, int number, std::atomic<int>& progress);
bool deleteMemo(int number);
// Reads some blocks. False at the end of the file, or when it cannot be played.
bool readMemo(int number, std::uint32_t first_block, std::uint32_t blocks, std::vector<std::int16_t>& samples);

// Accepts http addresses with the number of a private network, such as http://192.168.1.5:8000/memo.
bool isLocalEndpoint(std::string_view text);
std::string durationText(std::uint32_t seconds);

std::string formPage(const std::string& endpoint);
std::string answerPage(bool success);
// False when the submitted address cannot be used. An empty one removes it.
bool applyForm(const std::string& body, std::string& endpoint);

}  // namespace voice_memos
