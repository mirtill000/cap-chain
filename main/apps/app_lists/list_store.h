/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "list_data.h"

#include <apps/common/text_file/text_file.h>

// The lists in the storage, for the Lists app and the assistant. Away from the main loop.
namespace lists {

inline constexpr common::TextFile SavedFile = {"lists", "lists", MaximumSavedSize};

inline Lists load()
{
    return parse(common::loadTextFile(SavedFile));
}

inline bool save(const Lists& lists)
{
    return common::saveTextFile(SavedFile, serialize(lists));
}

}  // namespace lists
