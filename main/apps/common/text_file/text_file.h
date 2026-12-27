/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <string>

namespace common {

// A text in the storage, always whole: the old one is kept until the new one is written. Away from the main loop.
// The folder and the name have at most eight characters, without extension.
struct TextFile {
    const char* folder;
    const char* name;
    std::size_t maximumSize;
};

// Empty when it was never saved.
std::string loadTextFile(const TextFile& file);
bool saveTextFile(const TextFile& file, const std::string& text);

}  // namespace common
