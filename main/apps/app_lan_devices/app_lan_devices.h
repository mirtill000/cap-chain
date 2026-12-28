/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "known_devices.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/detail_view.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <cstddef>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

namespace lan_devices {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD3EFEE,
    .surface    = 0xF6FDFD,
    .text       = 0x1F6668,
    .secondary  = 0x5B9596,
    .accent     = 0x5DBDBC,
    .track      = 0xBCE2E1,
};

}  // namespace lan_devices

// Devices of the connected network, after asking on each new network.
class AppLanDevices : public mooncake::AppAbility {
public:
    AppLanDevices();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Connecting,
        Consent,
        List,
    };

    void connected();
    void search();
    void refresh();
    void learn();
    bool isNew(const LanDevice& device) const;
    void updateList(std::uint32_t now, input::KeyEvent event);
    void drawMessage() const;

    std::uint32_t _theme_color = lan_devices::Theme.background;
    common::Connection _connection;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::DetailView> _detail;
    input::KeyManager _key_manager;
    std::vector<LanDevice> _devices;
    // As they were before this search.
    lan_devices::KnownDevices _known;
    common::Worker _worker;
    std::string _network;
    bool _learned               = false;
    Page _page                  = Page::Connecting;
    std::size_t _shown          = 0;
    bool _dirty                 = true;
    std::uint32_t _refreshed_at = 0;
};
