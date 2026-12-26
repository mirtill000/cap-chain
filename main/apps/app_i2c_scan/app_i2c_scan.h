/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>

namespace i2c_scan {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD3E3D6,
    .surface    = 0xF7FCF8,
    .text       = 0x2F5A42,
    .secondary  = 0x658A74,
    .accent     = 0x6FAE8A,
    .track      = 0xBDD3C3,
};

}  // namespace i2c_scan

// Addresses that answer on the Grove port.
class AppI2cScan : public mooncake::AppAbility {
public:
    AppI2cScan();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void scan(std::uint32_t now);
    void show(const GroveScan& scan);

    std::uint32_t _theme_color = i2c_scan::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    common::Worker _worker;
    input::KeyManager _key_manager;
    bool _ready               = false;
    std::uint32_t _scanned_at = 0;
};
