/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "channel_data.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <array>
#include <cstdint>
#include <hal/hal.h>
#include <mooncake.h>
#include <smooth_ui_toolkit.hpp>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace wifi_channels {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xDDF1DF,
    .surface    = 0xF9FEF9,
    .text       = 0x2C6A4B,
    .secondary  = 0x67987C,
    .accent     = 0x72C295,
    .track      = 0xCDE7D3,
};

}  // namespace wifi_channels

// How busy each 2.4 GHz channel is, and which one to choose for a router.
class AppWifiChannels : public mooncake::AppAbility {
public:
    AppWifiChannels();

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
    void draw(std::uint32_t now);

    std::uint32_t _drawn_at    = 0;
    std::uint32_t _theme_color = wifi_channels::Theme.background;
    input::KeyManager _key_manager;
    std::vector<Heard> _heard;
    wifi_channels::Channels _channels;
    std::array<uitk::AnimateValue, wifi_channels::ChannelCount> _bars;
    int _selected  = 1;
    bool _scanning = false;
    bool _swept    = false;
    bool _moved    = false;
};
