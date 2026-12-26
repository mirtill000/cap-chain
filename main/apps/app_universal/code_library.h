/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "catalog.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace universal {

// The codes of one kind of devices. The lines are part of the text, which can not be copied or moved.
struct CodeLibrary {
    CodeLibrary()                              = default;
    CodeLibrary(const CodeLibrary&)            = delete;
    CodeLibrary& operator=(const CodeLibrary&) = delete;

    std::string text;
    std::array<std::vector<std::string_view>, MaximumButtons> codes;
};

// All of these wait for files or the network: call them away from the main loop.
bool isStored(const Category& category);
// Downloads the file from its authors, checks it and saves it.
bool download(const Category& category);
// Removes the file when it is damaged.
bool load(const Category& category, CodeLibrary& library);

}  // namespace universal
