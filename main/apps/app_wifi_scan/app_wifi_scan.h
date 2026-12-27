/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/detail_view.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/network_join/network_join.h>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

namespace wifi_scan {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD9F3F7,
    .surface    = 0xF8FEFF,
    .text       = 0x1E5F6E,
    .secondary  = 0x5593A0,
    .accent     = 0x5CC6D8,
    .track      = 0xCDE6EB,
};

}  // namespace wifi_scan

class AppWifiScan : public mooncake::AppAbility {
public:
    AppWifiScan();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    // Access points with the same name and security.
    struct Network {
        WifiNetwork strongest;
        int accessPoints = 0;
        // Sweeps since it was last received.
        int missed = 0;
    };

    void merge(const std::vector<WifiNetwork>& found);
    void refresh();
    void updateDetail(input::KeyEvent event, std::uint32_t now);
    // Of the network in the detail page.
    void connect();

    std::uint32_t _theme_color = wifi_scan::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::DetailView> _detail;
    input::KeyManager _key_manager;
    // Over the detail page.
    std::unique_ptr<NetworkJoin> _join;
    std::vector<Network> _networks;
    std::vector<std::string> _saved;
    bool _scanning = false;
    bool _swept    = false;
};
