/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "moved_text.h"

#include <hal/hal.h>
#include <mutex>

namespace {

std::mutex files;

// Only then the settings forget it.
bool write(const common::MovedText& moved, const std::string& text, bool among_settings)
{
    if (!common::saveTextFile(moved.file, text)) {
        return false;
    }
    if (among_settings) {
        GetHAL().saveAppText(moved.oldKey, "");
    }
    return true;
}

}  // namespace

namespace common {

std::string loadMovedText(const MovedText& moved)
{
    std::lock_guard<std::mutex> lock(files);
    // Newer than the file, after going back to an old version.
    const std::string old = GetHAL().loadAppText(moved.oldKey);
    if (old.empty()) {
        return loadTextFile(moved.file);
    }
    write(moved, old, true);
    return old;
}

bool saveMovedText(const MovedText& moved, const std::string& text)
{
    std::lock_guard<std::mutex> lock(files);
    return write(moved, text, !GetHAL().loadAppText(moved.oldKey).empty());
}

}  // namespace common
