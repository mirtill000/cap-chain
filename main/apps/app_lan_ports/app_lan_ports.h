/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "service_clues.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/text_view/text_view.h>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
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

// Open ports of one device of the connected network, what answers there and what the device seems to be. The user is
// asked on each new network.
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
        // How many ports.
        Range,
        Ports,
        Details,
    };

    enum class Stage : std::uint8_t {
        Checking,
        Identifying,
        Done,
        Failed,
    };

    void connected();
    void search();
    void showDevices();
    void showRange();
    void check(bool all);
    void showPorts();
    void updateCheck();
    void startIdentifying();
    void stopCheck();
    void showDetails();
    void goBack();
    void refresh();
    void refreshPorts();
    void drawMessage() const;

    std::uint32_t _theme_color = lan_ports::Theme.background;
    common::Connection _connection;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::TextView> _text;
    input::KeyManager _key_manager;
    std::vector<LanDevice> _devices;
    LanDevice _device;
    std::vector<std::uint16_t> _ports;
    std::vector<ServiceAnswer> _answers;
    lan_ports::Identity _identity;
    Stage _stage                = Stage::Done;
    std::size_t _shown_row      = 0;
    Page _page                  = Page::Connecting;
    std::size_t _shown          = 0;
    bool _searching             = false;
    bool _dirty                 = true;
    std::uint32_t _refreshed_at = 0;
};
