/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/detail_view.h>
#include <apps/common/list_view/list_view.h>
#include <array>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

namespace ble_scan {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xE0E6FB,
    .surface    = 0xFAFBFF,
    .text       = 0x354A8C,
    .secondary  = 0x7384BB,
    .accent     = 0x8CA0E8,
    .track      = 0xD3DBF5,
};

}  // namespace ble_scan

class AppBleScan : public mooncake::AppAbility {
public:
    AppBleScan();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void refresh();

    std::uint32_t _theme_color = ble_scan::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::DetailView> _detail;
    input::KeyManager _key_manager;
    // In order of appearance, so that rows do not move under the selector.
    std::vector<BleDevice> _devices;
    // Device of the detail page.
    BleDevice _shown;
    std::string _message;
    bool _scanning              = false;
    std::uint32_t _opened_at    = 0;
    std::uint32_t _refreshed_at = 0;
};
