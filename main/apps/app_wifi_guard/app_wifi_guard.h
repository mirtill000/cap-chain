/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "guard_data.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

namespace wifi_guard {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xE6E3F4,
    .surface    = 0xFBFAFF,
    .text       = 0x4A4478,
    .secondary  = 0x857FB0,
    .accent     = 0xA29ADB,
    .track      = 0xD8D4EC,
};

}  // namespace wifi_guard

// Warns about disconnection floods and about unknown access points with the name of a saved network.
class AppWifiGuard : public mooncake::AppAbility {
public:
    AppWifiGuard();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    struct Heard {
        WifiNetwork network;
        // Sweeps since it was last received.
        int missed = 0;
    };

    void merge(const std::vector<WifiNetwork>& found);
    void compareNetworks();
    void refresh();
    void open(std::size_t row);
    void toggle(std::size_t row);
    void warn();

    std::uint32_t _theme_color = wifi_guard::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    // Access points of one network.
    std::unique_ptr<::view::ListView> _detail;
    input::KeyManager _key_manager;
    wifi_guard::Trust _trust;
    common::Worker _worker;
    wifi_guard::Disconnections _disconnections;
    std::vector<std::string> _saved;
    std::vector<Heard> _heard;
    std::vector<wifi_guard::Watched> _watched;
    std::string _shown;
    int _flood_channel          = 0;
    std::uint32_t _refreshed_at = 0;
    bool _listening             = false;
    bool _swept                 = false;
    bool _warned                = false;
};
