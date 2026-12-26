/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// The kinds of devices in the infrared database of the Unleashed firmware, with the buttons that have codes.
namespace universal {

inline constexpr std::size_t MaximumButtons = 8;

struct ButtonInfo {
    // As in the database.
    std::string_view code;
    std::string_view label;
    // Of the dot beside the label, or 0.
    std::uint32_t color = 0;
};

struct Category {
    std::string_view title;
    std::string_view detail;
    // For a new remote.
    std::string_view remote;
    // Names in the repository and on the device, where names are short.
    std::string_view source;
    std::string_view file;
    std::size_t size       = 0;
    std::uint32_t checksum = 0;
    std::array<ButtonInfo, MaximumButtons> buttons;
};

// A fixed revision, so that the files never change under the sizes and checksums below.
inline constexpr std::string_view SourceUrl =
    "https://raw.githubusercontent.com/DarkFlippers/unleashed-firmware/151f938cb6ccba86df79864638d310ea225f9ba7/"
    "applications/main/infrared/resources/infrared/assets/";

inline constexpr std::array<Category, 6> Categories = {{
    {"TVs",
     "Power, volume, channels",
     "TV",
     "tv.ir",
     "irdb/tv.ir",
     99445,
     0x4960F75DU,
     {{{"Power", "Power"},
       {"Mute", "Mute"},
       {"Vol_up", "Vol +"},
       {"Vol_dn", "Vol -"},
       {"Ch_next", "CH +"},
       {"Ch_prev", "CH -"}}}},
    {"Audio",
     "Soundbars and hi-fi",
     "Audio",
     "audio.ir",
     "irdb/audio.ir",
     158667,
     0x6FCE9BA3U,
     {{{"Power", "Power"},
       {"Mute", "Mute"},
       {"Vol_up", "Vol +"},
       {"Vol_dn", "Vol -"},
       {"Play", "Play"},
       {"Pause", "Pause"},
       {"Prev", "Prev"},
       {"Next", "Next"}}}},
    {"Projectors",
     "Power, volume, play",
     "Projector",
     "projectors.ir",
     "irdb/proj.ir",
     59908,
     0xD311467AU,
     {{{"Power", "Power"},
       {"Mute", "Mute"},
       {"Vol_up", "Vol +"},
       {"Vol_dn", "Vol -"},
       {"Play", "Play"},
       {"Pause", "Pause"}}}},
    {"Fans",
     "Power, speed, timer",
     "Fan",
     "fans.ir",
     "irdb/fans.ir",
     257266,
     0x7B087343U,
     {{{"Power", "Power"},
       {"Mode", "Mode"},
       {"Speed_up", "Speed +"},
       {"Speed_dn", "Speed -"},
       {"Rotate", "Rotate"},
       {"Timer", "Timer"}}}},
    {"Air con",
     "Off, dry, cool, heat",
     "Air con",
     "ac.ir",
     "irdb/ac.ir",
     202376,
     0xB2CD9025U,
     {{{"Off", "Off"},
       {"Dh", "Dry"},
       {"Cool_hi", "Cool max"},
       {"Cool_lo", "Cool min"},
       {"Heat_hi", "Heat max"},
       {"Heat_lo", "Heat min"}}}},
    {"LED lights",
     "On, off, colors",
     "LED light",
     "leds.ir",
     "irdb/leds.ir",
     128128,
     0x24627823U,
     {{{"Power_on", "On"},
       {"Power_off", "Off"},
       {"Brightness_up", "Light +"},
       {"Brightness_dn", "Light -"},
       {"Red", "Red", 0xF07B6C},
       {"Green", "Green", 0x7CC66B},
       {"Blue", "Blue", 0x72A7EE},
       {"White", "White", 0xD9D9D9}}}},
}};

}  // namespace universal
