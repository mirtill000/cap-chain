/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "code_library.h"

#include <apps/app_remotes/ir_file.h>
#include <cstdint>
#include <cstdio>
#include <hal/hal.h>
#include <unistd.h>

namespace {

using namespace universal;

constexpr char Folder[]    = "irdb";
constexpr char Temporary[] = "irdb/new.tmp";

bool isIntact(const Category& category, std::string_view text)
{
    std::uint32_t hash = 2166136261U;
    for (const char character : text) {
        hash = (hash ^ static_cast<std::uint8_t>(character)) * 16777619U;
    }
    return text.size() == category.size && hash == category.checksum;
}

bool readFile(const std::string& path, std::string& text)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    const bool complete = std::fread(text.data(), 1, text.size(), file) == text.size() && std::fgetc(file) == EOF;
    std::fclose(file);
    return complete;
}

}  // namespace

namespace universal {

bool isStored(const Category& category)
{
    std::FILE* file = std::fopen(GetHAL().fileSystemPath(category.file).c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    const bool complete = std::fseek(file, 0, SEEK_END) == 0 && std::ftell(file) == static_cast<long>(category.size);
    std::fclose(file);
    return complete;
}

bool download(const Category& category)
{
    std::string text;
    text.reserve(category.size);
    const std::string url = std::string(SourceUrl) + std::string(category.source);
    if (!GetHAL().httpGet(url, category.size, text) || !isIntact(category, text) ||
        !GetHAL().ensureFileSystemDirectory(Folder)) {
        return false;
    }

    const std::string temporary = GetHAL().fileSystemPath(Temporary);
    const std::string path      = GetHAL().fileSystemPath(category.file);
    std::FILE* file             = std::fopen(temporary.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    bool saved = std::fwrite(text.data(), 1, text.size(), file) == text.size() && std::fflush(file) == 0 &&
                 fsync(fileno(file)) == 0;
    saved = std::fclose(file) == 0 && saved;
    if (saved) {
        std::remove(path.c_str());
        saved = std::rename(temporary.c_str(), path.c_str()) == 0;
    }
    if (!saved) {
        std::remove(temporary.c_str());
    }
    return saved;
}

bool load(const Category& category, CodeLibrary& library)
{
    const std::string path = GetHAL().fileSystemPath(category.file);
    library.text.resize(category.size);
    if (!readFile(path, library.text) || !isIntact(category, library.text)) {
        std::remove(path.c_str());
        return false;
    }
    IrRawSignal signal;
    return remotes::indexIrFile(library.text, [&](std::string_view name, std::string_view lines) {
        for (std::size_t button = 0; button < category.buttons.size(); ++button) {
            // A few recordings of the database start in the wrong place and can not be sent.
            if (category.buttons[button].code == name && remotes::readIrSignal(lines, signal)) {
                library.codes[button].push_back(lines);
            }
        }
        return true;
    });
}

}  // namespace universal
