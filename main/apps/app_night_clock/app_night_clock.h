/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <cstddef>
#include <hal/hal.h>
#include <cstdint>
#include <mooncake.h>

// A clock for the bedside table: large digits in the dark, and a soft light with OK.
class AppNightClock : public mooncake::AppAbility {
public:
    AppNightClock();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void applyBrightness(int brightness);
    void draw(const DateTime& time, bool valid, std::uint32_t now) const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::size_t _level = 1;
    // Chosen in Settings.
    int _usual_brightness = 0;
    // Zero when it must be set again.
    int _applied              = 0;
    bool _lamp                = false;
    std::uint32_t _lamp_since = 0;
    std::uint32_t _touched_at = 0;
    std::uint32_t _drawn_at   = 0;
    bool _dirty               = true;
};
