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

// Sets of three actions, one for each button of the device. No dependency on the hardware.
namespace quick_keys {

inline constexpr std::size_t KeyCount    = 3;
inline constexpr std::size_t MaximumSets = 6;

struct Key {
    enum class Kind : std::uint8_t {
        None,
        // A signal of Remotes or of IR Copy.
        Signal,
        Macro,
    };

    Kind kind        = Kind::None;
    std::size_t slot = 0;
    std::string macro;

    bool operator==(const Key& other) const
    {
        return kind == other.kind && slot == other.slot && macro == other.macro;
    }
};

// PREV, OK and NEXT.
using KeySet = std::array<Key, KeyCount>;

struct KeySets {
    // Never empty.
    std::vector<KeySet> sets = {KeySet{}};
    std::size_t current      = 0;
};

std::string serialize(const KeySets& keys);
// What is damaged is an empty key.
KeySets parse(std::string_view text);

// A free slot is used again by another signal: its keys must not send it. True when something changed.
bool forgetSignals(KeySets& keys, const std::vector<std::size_t>& slots);
bool renameMacro(KeySets& keys, std::string_view from, const std::string& to);
bool forgetMacro(KeySets& keys, std::string_view name);
// The last one becomes empty.
void removeSet(KeySets& keys, std::size_t index);

}  // namespace quick_keys
