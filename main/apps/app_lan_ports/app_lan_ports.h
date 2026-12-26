/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <vector>

namespace lan_ports {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xE4EACB,
    .surface    = 0xFBFDF3,
    .text       = 0x55602B,
    .secondary  = 0x858F59,
    .accent     = 0xAABD66,
    .track      = 0xD2DBAF,
};

}  // namespace lan_ports

// Services offered by one device of the connected network, after asking on each new network.
class AppLanPorts : public mooncake::AppAbility {
public:
    AppLanPorts();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Connecting,
        Consent,
        Devices,
        Ports,
    };

    void connected();
    void search();
    void showDevices();
    void check();
    void refresh();
    void drawMessage() const;

    std::uint32_t _theme_color = lan_ports::Theme.background;
    common::Connection _connection;
    std::unique_ptr<::view::ListView> _list;
    input::KeyManager _key_manager;
    std::vector<LanDevice> _devices;
    LanDevice _device;
    Page _page                  = Page::Connecting;
    std::size_t _shown          = 0;
    bool _searching             = false;
    bool _dirty                 = true;
    std::uint32_t _refreshed_at = 0;
};
