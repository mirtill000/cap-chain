/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <string>

namespace ble_remote {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD5E9FB,
    .surface    = 0xF8FCFF,
    .text       = 0x2A5788,
    .secondary  = 0x6790B9,
    .accent     = 0x6FB1EA,
    .track      = 0xBDDAF3,
};

}  // namespace ble_remote

// Controls music, volume, slides and the camera of a phone or computer over Bluetooth.
class AppBleRemote : public mooncake::AppAbility {
public:
    AppBleRemote();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void refresh();
    void updateMenu(std::uint32_t now, input::KeyEvent event);
    void updateKeys(std::uint32_t now, input::KeyEvent event);
    void press(int pad, std::uint32_t now);
    void drawKeys() const;

    std::uint32_t _theme_color = ble_remote::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    input::KeyManager _key_manager;
    std::string _message;
    // Set of keys on the screen, none in the menu.
    int _set                    = -1;
    int _lit                    = -1;
    bool _connected             = false;
    bool _dirty                 = true;
    std::uint32_t _lit_until    = 0;
    std::uint32_t _refreshed_at = 0;
};
