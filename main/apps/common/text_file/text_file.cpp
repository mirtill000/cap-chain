/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "text_file.h"

#include <cstdio>
#include <hal/hal.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

std::string pathOf(const common::TextFile& file, const char* extension)
{
    return GetHAL().fileSystemPath(std::string(file.folder) + "/" + file.name + extension);
}

bool exists(const std::string& path)
{
    struct stat details = {};
    return stat(path.c_str(), &details) == 0;
}

}  // namespace

namespace common {

std::string loadTextFile(const TextFile& file)
{
    std::string path = pathOf(file, ".txt");
    if (path.empty()) {
        return {};
    }
    // It was being replaced when the device turned off.
    if (!exists(path)) {
        path = pathOf(file, ".bak");
    }
    std::FILE* input = std::fopen(path.c_str(), "rb");
    if (input == nullptr) {
        return {};
    }
    std::string text(file.maximumSize, '\0');
    text.resize(std::fread(text.data(), 1, text.size(), input));
    std::fclose(input);
    return text;
}

bool saveTextFile(const TextFile& file, const std::string& text)
{
    const std::string current   = pathOf(file, ".txt");
    const std::string backup    = pathOf(file, ".bak");
    const std::string temporary = pathOf(file, ".tmp");
    if (current.empty() || text.size() > file.maximumSize || !GetHAL().ensureFileSystemDirectory(file.folder)) {
        return false;
    }
    std::FILE* output = std::fopen(temporary.c_str(), "wb");
    if (output == nullptr) {
        return false;
    }
    bool success = std::fwrite(text.data(), 1, text.size(), output) == text.size() && std::fflush(output) == 0 &&
                   fsync(fileno(output)) == 0;
    success = std::fclose(output) == 0 && success;
    if (!success) {
        std::remove(temporary.c_str());
        return false;
    }
    // FAT does not rename over a file.
    if (exists(current)) {
        std::remove(backup.c_str());
        if (std::rename(current.c_str(), backup.c_str()) != 0) {
            std::remove(temporary.c_str());
            return false;
        }
    }
    return std::rename(temporary.c_str(), current.c_str()) == 0;
}

}  // namespace common
