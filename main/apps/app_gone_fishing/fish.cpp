/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "fish.h"

#include <algorithm>

namespace gone_fishing {

int Album::count() const
{
    return static_cast<int>(std::count_if(_sizes.begin(), _sizes.end(), [](int size) { return size > 0; }));
}

bool Album::add(std::size_t fish, int size)
{
    if (fish >= _sizes.size() || size <= _sizes[fish]) {
        return false;
    }
    _sizes[fish] = size;
    return true;
}

std::string Album::serialize() const
{
    std::string text;
    for (const int size : _sizes) {
        text += std::to_string(size) + " ";
    }
    return text;
}

Album Album::parse(std::string_view text)
{
    Album album;
    for (std::size_t fish = 0; fish < AllFish.size() && !text.empty(); ++fish) {
        const auto word = text.substr(0, text.find(' '));
        text.remove_prefix(std::min(text.size(), word.size() + 1));
        int size = 0;
        for (const char digit : word) {
            size = digit >= '0' && digit <= '9' && size < 1000 ? size * 10 + digit - '0' : 1000;
        }
        if (size >= AllFish[fish].smallest && size <= AllFish[fish].largest) {
            album._sizes[fish] = size;
        }
    }
    return album;
}

}  // namespace gone_fishing
