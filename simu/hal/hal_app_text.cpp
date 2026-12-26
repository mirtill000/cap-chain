/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <fstream>
#include <iterator>

std::string Hal::loadAppText(const char* key) const
{
    std::ifstream file(fileSystemPath(std::string("nvs_") + key + ".txt"), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

bool Hal::saveAppText(const char* key, const std::string& text)
{
    std::ofstream file(fileSystemPath(std::string("nvs_") + key + ".txt"), std::ios::binary);
    file << text;
    return static_cast<bool>(file.flush());
}
