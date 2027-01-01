/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace ble_finder {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFBE1EE,
    .surface    = 0xFFF9FC,
    .text       = 0x8A3468,
    .secondary  = 0xB97299,
    .accent     = 0xE88DBB,
    .track      = 0xF3CFE0,
};

}  // namespace ble_finder

// Guides to a Bluetooth device with its received power.
class AppBleFinder : public mooncake::AppAbility {
public:
    AppBleFinder();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void refresh();
    void updateFinder(std::uint32_t now, input::KeyEvent event);
    void drawFinder(std::uint32_t now);
    bool found() const;

    std::uint32_t _theme_color = ble_finder::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    input::KeyManager _key_manager;
    // In order of appearance, so that rows do not move under the selector.
    std::vector<BleDevice> _devices;
    BleDevice _target;
    std::string _message;
    // From 0, far, to 1, near.
    uitk::AnimateValue _closeness;
    bool _finding               = false;
    bool _sound                 = true;
    bool _scanning              = false;
    std::uint32_t _opened_at    = 0;
    std::uint32_t _refreshed_at = 0;
    std::uint32_t _beeped_at    = 0;
    std::uint32_t _drawn_at     = 0;
};
