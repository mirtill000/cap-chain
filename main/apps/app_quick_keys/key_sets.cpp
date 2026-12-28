/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "key_sets.h"

#include <algorithm>
#include <charconv>

namespace quick_keys {

namespace {

template <typename Change>
bool changeKeys(KeySets& keys, const Change& change)
{
    bool changed = false;
    for (auto& set : keys.sets) {
        for (auto& key : set) {
            const Key before = key;
            change(key);
            changed = changed || !(key == before);
        }
    }
    return changed;
}

bool readNumber(std::string_view text, std::size_t& number)
{
    const auto result = std::from_chars(text.data(), text.data() + text.size(), number);
    return result.ec == std::errc() && result.ptr == text.data() + text.size();
}

}  // namespace

// The number of the current set, then a line for each key: "s17" is a signal, "mMovie" a macro, "-" nothing.
std::string serialize(const KeySets& keys)
{
    std::string text = std::to_string(keys.current);
    for (const auto& set : keys.sets) {
        for (const auto& key : set) {
            text += '\n';
            if (key.kind == Key::Kind::Signal) {
                text += "s" + std::to_string(key.slot);
            } else {
                text += key.kind == Key::Kind::Macro ? "m" + key.macro : "-";
            }
        }
    }
    return text;
}

KeySets parse(std::string_view text)
{
    constexpr std::size_t MaximumSlot = 999;
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const auto end = std::min(text.find('\n'), text.size());
        lines.push_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    KeySets keys;
    if (lines.empty() || !readNumber(lines.front(), keys.current)) {
        return {};
    }
    keys.sets.clear();
    for (std::size_t first = 1; first < lines.size() && keys.sets.size() < MaximumSets; first += KeyCount) {
        KeySet set;
        for (std::size_t index = 0; index < KeyCount && first + index < lines.size(); ++index) {
            const auto line = lines[first + index];
            auto& key       = set[index];
            if (line.size() > 1 && line.front() == 'm') {
                key.kind  = Key::Kind::Macro;
                key.macro = std::string(line.substr(1));
            } else if (std::size_t slot = 0; line.size() > 1 && line.front() == 's' &&
                                             readNumber(line.substr(1), slot) && slot <= MaximumSlot) {
                key.kind = Key::Kind::Signal;
                key.slot = slot;
            }
        }
        keys.sets.push_back(std::move(set));
    }
    if (keys.sets.empty()) {
        return {};
    }
    keys.current = std::min(keys.current, keys.sets.size() - 1);
    return keys;
}

bool forgetSignals(KeySets& keys, const std::vector<std::size_t>& slots)
{
    return changeKeys(keys, [&slots](Key& key) {
        if (key.kind == Key::Kind::Signal && std::find(slots.begin(), slots.end(), key.slot) != slots.end()) {
            key = {};
        }
    });
}

bool renameMacro(KeySets& keys, std::string_view from, const std::string& to)
{
    return changeKeys(keys, [from, &to](Key& key) {
        if (key.kind == Key::Kind::Macro && key.macro == from) {
            key.macro = to;
        }
    });
}

bool forgetMacro(KeySets& keys, std::string_view name)
{
    // The name may be the one of a key.
    const std::string removed(name);
    return changeKeys(keys, [&removed](Key& key) {
        if (key.kind == Key::Kind::Macro && key.macro == removed) {
            key = {};
        }
    });
}

void removeSet(KeySets& keys, std::size_t index)
{
    if (index >= keys.sets.size()) {
        return;
    }
    keys.sets.erase(keys.sets.begin() + static_cast<std::ptrdiff_t>(index));
    if (keys.sets.empty()) {
        keys.sets.emplace_back();
    }
    if (keys.current > index) {
        --keys.current;
    }
    keys.current = std::min(keys.current, keys.sets.size() - 1);
}

}  // namespace quick_keys
