/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "list_data.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/text_view/text_view.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <mutex>
#include <optional>
#include <string>

namespace lists {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD8F0E0,
    .surface    = 0xFFFFFF,
    .text       = 0x2F6B4F,
    .secondary  = 0x6B9A82,
    .accent     = 0x7CC49C,
    .track      = 0xC2E2CE,
};

}  // namespace lists

// Shopping, things to do and notes: ticked with the buttons, written with a phone or by the assistant.
class AppLists : public mooncake::AppAbility {
public:
    AppLists();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Home,
        Items,
        Notes,
        Note,
        Edit,
    };

    // Written by the web server task.
    struct Received {
        std::mutex mutex;
        lists::Lists lists;
        bool ready = false;
    };

    void show(Page page, std::size_t selected = 0);
    void refresh();
    void updateList(std::uint32_t now, input::KeyEvent event);
    void choose();
    void chooseItem();
    void goBack();
    void updateNote(std::uint32_t now, input::KeyEvent event);
    void startEditing();
    void updateEditing(std::uint32_t now, input::KeyEvent event);
    void stopEditing();
    void save();

    std::uint32_t _theme_color = lists::Theme.background;
    common::Connection _connection;
    common::Worker _worker;
    input::KeyManager _key_manager;
    lists::Lists _lists;
    bool _loaded      = false;
    Page _page        = Page::Home;
    lists::Kind _kind = lists::Kind::Shopping;
    std::size_t _note = 0;
    bool _confirming  = false;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::TextView> _text;
    std::shared_ptr<Received> _received;
    std::string _address;
    bool _dirty = true;
};
