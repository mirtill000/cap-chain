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

// The display and the LED as a torch, with some colors and an SOS signal.
class AppLight : public mooncake::AppAbility {
public:
    AppLight();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void show(std::uint32_t now);

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::size_t _color        = 0;
    bool _sos                 = false;
    bool _lit                 = false;
    bool _label               = false;
    bool _dirty               = true;
    int _brightness           = 0;
    std::uint32_t _sos_since  = 0;
    std::uint32_t _touched_at = 0;
};
