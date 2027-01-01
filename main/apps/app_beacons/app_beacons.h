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

namespace beacons {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFFEBD6,
    .surface    = 0xFFFBF5,
    .text       = 0x7A4A22,
    .secondary  = 0xB0835A,
    .accent     = 0xF2A65A,
    .track      = 0xF8D9B8,
};

}  // namespace beacons

class AppBeacons : public mooncake::AppAbility {
public:
    AppBeacons();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void refresh();
    void drawExplanation() const;

    std::uint32_t _theme_color = beacons::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::DetailView> _detail;
    input::KeyManager _key_manager;
    // In order of appearance, so that rows do not move under the selector.
    std::vector<BleDevice> _devices;
    // Device of the detail page.
    BleDevice _shown;
    std::string _message;
    // The page after the details.
    bool _explaining            = false;
    bool _explained             = false;
    bool _scanning              = false;
    std::uint32_t _opened_at    = 0;
    std::uint32_t _refreshed_at = 0;
};
