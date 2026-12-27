/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <cstddef>
#include <cstdint>
#include <mooncake.h>

// The four flying games, one lesson after the other.
class AppFlightSchool : public mooncake::AppAbility {
public:
    AppFlightSchool();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void draw() const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    // Lessons already passed.
    std::size_t _passed = 0;
    std::size_t _shown  = 0;
    bool _dirty         = true;
};
