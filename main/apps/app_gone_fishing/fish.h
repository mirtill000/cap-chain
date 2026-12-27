/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// The fish of the lake, and the album of those that were caught. No dependency on the display.
namespace gone_fishing {

struct Fish {
    const char* name;
    // Centimeters.
    int smallest;
    int largest;
    int points;
    // From 0 to 1: how hard it pulls.
    float strength;
    // Where it lives, from 0 near to 1 far away, and how common it is there.
    float place;
    float share;
};

inline constexpr std::array<Fish, 8> AllFish = {{
    {"Pebble", 6, 14, 10, 0.10F, 0.0F, 1.0F},
    {"Sunny", 12, 24, 15, 0.20F, 0.2F, 1.0F},
    {"Minty", 18, 34, 20, 0.35F, 0.4F, 0.9F},
    {"Stripes", 24, 45, 30, 0.45F, 0.6F, 0.8F},
    {"Blossom", 30, 55, 40, 0.55F, 0.75F, 0.7F},
    {"Whiskers", 45, 80, 60, 0.70F, 0.9F, 0.6F},
    {"Moonfin", 60, 100, 80, 0.85F, 1.0F, 0.4F},
    {"Old King", 90, 140, 150, 1.0F, 1.0F, 0.14F},
}};

// Where the album is saved, also for the aquarium.
inline constexpr char AlbumKey[] = "fish_album";

// Largest size of each fish, 0 when it was never caught.
class Album {
public:
    int size(std::size_t fish) const
    {
        return _sizes[fish];
    }
    int count() const;
    // True for a new fish or for a larger one.
    bool add(std::size_t fish, int size);

    std::string serialize() const;
    // Whatever cannot be right is left out.
    static Album parse(std::string_view text);

private:
    std::array<int, AllFish.size()> _sizes{};
};

}  // namespace gone_fishing
