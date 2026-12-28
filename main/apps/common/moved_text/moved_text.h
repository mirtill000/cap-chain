/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/text_file/text_file.h>
#include <string>

namespace common {

// A long text that was once among the settings, where it left little room for the rest. It moves to the storage the
// first time. Written in full by one task at a time: better away from the main loop.
struct MovedText {
    TextFile file;
    const char* oldKey;
};

inline constexpr MovedText SavedForecast    = {{"data", "forecast", 2000}, "weather_last"};
inline constexpr MovedText SavedLanDevices  = {{"data", "lan", 4000}, "lan_known"};
inline constexpr MovedText SavedTrustedWifi = {{"data", "wifi", 8000}, "wifi_trust"};

std::string loadMovedText(const MovedText& moved);
bool saveMovedText(const MovedText& moved, const std::string& text);

}  // namespace common
