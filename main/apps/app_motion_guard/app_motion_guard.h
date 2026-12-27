/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "guard_rules.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/motion/motion_sensor.h>
#include <cstdint>
#include <mooncake.h>
#include <optional>
#include <string>

namespace motion_guard {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xDFF0E4,
    .surface    = 0xFAFDFB,
    .text       = 0x2C5E46,
    .secondary  = 0x6B9A82,
    .accent     = 0x74BE96,
    .track      = 0xC6E2D1,
};

}  // namespace motion_guard

// Rings when someone moves the device that was left on a table.
class AppMotionGuard : public mooncake::AppAbility {
public:
    AppMotionGuard();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    // False when the app closes.
    bool handle(input::KeyEvent event, std::uint32_t now);
    void changeAlertness(int change);
    void enter(motion_guard::State state, std::uint32_t now);
    void sound(std::uint32_t now);
    void setLed(bool on);
    void restoreVolume();
    // How long OK has been held to turn it off, from 0 to 1.
    float held(std::uint32_t now) const;
    void draw(std::uint32_t now) const;
    void drawTile(int beat) const;

    std::uint32_t _theme_color = motion_guard::Theme.background;
    input::KeyManager _key_manager;
    motion::MotionSensor _sensor;
    motion_guard::Guard _guard;
    motion_guard::Alertness _alertness = motion_guard::Alertness::Normal;
    motion_guard::State _shown         = motion_guard::State::Off;
    std::optional<std::uint32_t> _held_since;
    std::optional<int> _usual_volume;
    std::uint32_t _sounded_at = 0;
    std::uint32_t _drawn_at   = 0;
    int _shown_second         = 0;
    // Time of the last alarm, for who comes back.
    std::string _last_alarm;
    bool _led   = false;
    bool _high  = false;
    bool _still = false;
};
