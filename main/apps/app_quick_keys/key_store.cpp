/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "key_store.h"

#include <hal/hal.h>

namespace quick_keys {

namespace {

constexpr char SavedKey[] = "quick_keys";

}  // namespace

KeySets load()
{
    return parse(GetHAL().loadAppText(SavedKey));
}

bool save(const KeySets& keys)
{
    return GetHAL().saveAppText(SavedKey, serialize(keys));
}

void forgetSignals(const std::vector<std::size_t>& slots)
{
    if (auto keys = load(); forgetSignals(keys, slots)) {
        save(keys);
    }
}

void renameMacro(std::string_view from, const std::string& to)
{
    if (auto keys = load(); renameMacro(keys, from, to)) {
        save(keys);
    }
}

void forgetMacro(std::string_view name)
{
    if (auto keys = load(); forgetMacro(keys, name)) {
        save(keys);
    }
}

}  // namespace quick_keys
