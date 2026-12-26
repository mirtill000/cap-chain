/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "qr_data.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <mutex>
#include <optional>
#include <string>

namespace qr {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xE4DAF6,
    .surface    = 0xFFFFFF,
    .text       = 0x4E3A7C,
    .secondary  = 0x8671B3,
    .accent     = 0x9B7FD4,
    .track      = 0xD3C5EE,
};

}  // namespace qr

// Shows a guest Wi-Fi network, a contact and a link as QR codes. They are written with a phone.
class AppQr : public mooncake::AppAbility {
public:
    AppQr();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Codes,
        Edit,
    };

    // Written by the web server task.
    struct Received {
        std::mutex mutex;
        qr::Codes codes;
        bool ready = false;
    };

    void startEditing();
    void updateEditing(input::KeyEvent event);
    void stopEditing();
    void draw();
    void drawCode(const std::string& text, const std::string& title, const std::string& hint, int dot);

    std::uint32_t _theme_color = qr::Theme.background;
    common::Connection _connection;
    input::KeyManager _key_manager;
    qr::Codes _codes;
    std::shared_ptr<Received> _received;
    std::string _address;
    Page _page  = Page::Codes;
    int _shown  = 0;
    bool _dirty = true;
};
