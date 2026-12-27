/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Shopping, things to do and notes. No dependency on the hardware.
namespace lists {

enum class Kind : std::uint8_t {
    Shopping,
    ToDo,
};

inline constexpr std::size_t KindCount       = 2;
inline constexpr std::size_t MaximumItems    = 40;
inline constexpr std::size_t MaximumItemSize = 60;
inline constexpr std::size_t MaximumNotes    = 20;
inline constexpr std::size_t MaximumNoteSize = 600;
// Of the saved text.
inline constexpr std::size_t MaximumSavedSize = 32 * 1024;
// Of a form with everything, encoded.
inline constexpr std::size_t MaximumFormSize = 64 * 1024;

struct Item {
    std::string text;
    bool done = false;

    bool operator==(const Item& other) const
    {
        return text == other.text && done == other.done;
    }
};

struct Lists {
    std::array<std::vector<Item>, KindCount> items;
    // From the newest.
    std::vector<std::string> notes;

    std::vector<Item>& of(Kind kind)
    {
        return items[static_cast<std::size_t>(kind)];
    }
    const std::vector<Item>& of(Kind kind) const
    {
        return items[static_cast<std::size_t>(kind)];
    }
    bool operator==(const Lists& other) const
    {
        return items == other.items && notes == other.notes;
    }
};

enum class Added : std::uint8_t {
    Yes,
    // It was there, or it was done and now is not.
    Already,
    Full,
    Empty,
};

const char* kindName(Kind kind);
std::size_t openCount(const std::vector<Item>& items);

Added addItem(std::vector<Item>& items, std::string_view text);
// Marks as done the item with this name, or the only one that contains it. Returns it, or nothing.
const Item* checkOff(std::vector<Item>& items, std::string_view text);
void removeDone(std::vector<Item>& items);
// Those still open first.
void sortItems(std::vector<Item>& items);
Added addNote(Lists& lists, std::string_view text);
// Its first line.
std::string noteTitle(const std::string& note);

std::string serialize(const Lists& lists);
// Damaged lines are left out.
Lists parse(std::string_view text);

/* ---------------------------------- Phone --------------------------------- */

std::string formPage(const Lists& lists);
std::string answerPage(bool success);
// Items that stay in the text stay done.
bool applyForm(std::string_view body, Lists& lists);

}  // namespace lists
