/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "stopwatch.h"

#include <apps/common/key_manager/key_manager.h>
#include <cstdint>
#include <mooncake.h>

// A stopwatch with laps, which goes on while other apps are used.
class AppStopwatch : public mooncake::AppAbility {
public:
    AppStopwatch();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void draw(std::uint32_t now) const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    stopwatch::Stopwatch _stopwatch;
    bool _dirty = true;
};
