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
#include <deque>
#include <mooncake.h>

namespace wifi_signal {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFCE6D4,
    .surface    = 0xFFFBF7,
    .text       = 0x8C4E22,
    .secondary  = 0xBB855E,
    .accent     = 0xF0A266,
    .track      = 0xF5DAC3,
};

}  // namespace wifi_signal

// Signal of the connected network while walking around.
class AppWifiSignal : public mooncake::AppAbility {
public:
    AppWifiSignal();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void draw(std::uint32_t now);

    std::uint32_t _theme_color = wifi_signal::Theme.background;
    common::Connection _connection;
    input::KeyManager _key_manager;
    // Power in dBm, one value each second.
    std::deque<int> _samples;
    std::uint32_t _sampled_at = 0;
    std::uint32_t _drawn_at   = 0;
};
