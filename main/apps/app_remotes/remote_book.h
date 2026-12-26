/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace remotes {

// The first slots belong to IR Copy, which uses five of them.
inline constexpr std::size_t CopySlotCount   = 5;
inline constexpr std::size_t FirstSlot       = 16;
inline constexpr std::size_t MaximumRemotes  = 12;
inline constexpr std::size_t MaximumButtons  = 32;
inline constexpr std::size_t MaximumMacros   = 12;
inline constexpr std::size_t MaximumSteps    = 16;
inline constexpr std::size_t MaximumNameSize = 16;
inline constexpr std::uint32_t MaximumWaitMs = 60000;
inline constexpr std::uint32_t DefaultWaitMs = 500;

struct Button {
    std::string name;
    std::size_t slot = 0;
};

struct Remote {
    std::string name;
    std::vector<Button> buttons;
};

struct Step {
    std::size_t slot     = 0;
    std::uint32_t waitMs = DefaultWaitMs;
};

struct Macro {
    std::string name;
    std::vector<Step> steps;
};

struct Book {
    std::vector<Remote> remotes;
    std::vector<Macro> macros;
};

std::string serializeBook(const Book& book);
// Rejects text that is damaged, incomplete or out of the limits above.
bool parseBook(std::string_view text, Book& book);

std::optional<std::size_t> findFreeSlot(const Book& book);
// Removes the macro steps that use a deleted signal.
void removeSteps(Book& book, std::size_t slot);

enum class LoadResult : std::uint8_t {
    Loaded,
    Empty,
    Damaged,
};

// Signals stay in the files of IR Copy; "ir/remotes.dat" holds names and macros.
LoadResult loadBook(Book& book);
bool saveBook(const Book& book);

// Sony devices ignore a command received fewer than three times.
IrRawSignal withRequiredRepeats(IrRawSignal signal);

}  // namespace remotes
