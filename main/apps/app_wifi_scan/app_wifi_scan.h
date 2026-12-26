/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "detail_view.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <vector>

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

    std::uint32_t _theme_color = wifi_scan::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<wifi_scan::DetailView> _detail;
    input::KeyManager _key_manager;
    std::vector<Network> _networks;
    bool _scanning = false;
    bool _swept    = false;
};
