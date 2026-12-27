/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "power_save.h"

#include <hal/hal.h>
#include <optional>

namespace {

constexpr char SavedKey[] = "power_save";

std::optional<bool> current;

}  // namespace

namespace power_save {

bool enabled()
{
    if (!current) {
        current = GetHAL().loadAppText(SavedKey) != "off";
    }
    return *current;
}

bool setEnabled(bool enabled)
{
    if (!GetHAL().saveAppText(SavedKey, enabled ? "" : "off")) {
        return false;
    }
    current = enabled;
    return true;
}

}  // namespace power_save
