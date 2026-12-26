/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/detail_view.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

namespace ble_trackers {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xF9E9BE,
    .surface    = 0xFFFCF2,
    .text       = 0x735619,
    .secondary  = 0xA5884A,
    .accent     = 0xE5B84B,
    .track      = 0xEFDDA9,
};

}  // namespace ble_trackers

// Location trackers nearby, and for how long they have been.
class AppBleTrackers : public mooncake::AppAbility {
public:
    AppBleTrackers();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    struct Tracker {
        BleDevice device;
        std::uint32_t firstHeard = 0;
        std::uint32_t lastHeard  = 0;
    };

    void merge(std::uint32_t now);
    void refresh();

    std::uint32_t _theme_color = ble_trackers::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::DetailView> _detail;
    input::KeyManager _key_manager;
    // In order of appearance. Kept until the app is closed.
    std::vector<Tracker> _trackers;
    std::string _message;
    std::size_t _shown          = 0;
    bool _scanning              = false;
    std::uint32_t _opened_at    = 0;
    std::uint32_t _refreshed_at = 0;
};
