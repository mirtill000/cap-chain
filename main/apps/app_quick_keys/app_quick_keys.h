/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "key_sets.h"

#include <apps/app_remotes/macro_player.h>
#include <apps/app_remotes/remote_book.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The three buttons of the device send three signals or macros of Remotes, with one press.
class AppQuickKeys : public mooncake::AppAbility {
public:
    AppQuickKeys();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Keys,
        // The sets, and what can be done with them.
        Sets,
        // The three keys of a set.
        Edit,
        // Remotes and macros, then the signals of one.
        Group,
        Item,
    };

    // Its name and where it comes from.
    using Label = std::pair<std::string, std::string>;

    void show(Page page, std::size_t selected = 0);
    void fillList(std::size_t selected);
    void choose(std::size_t selected);
    void setKey(quick_keys::Key key);
    void save();
    Label labelOf(const quick_keys::Key& key) const;
    std::string setName(const quick_keys::KeySet& set) const;
    const quick_keys::KeySet& currentSet() const
    {
        return _keys.sets[_keys.current];
    }

    void updateKeys(std::uint32_t now, input::KeyEvent event);
    void updateRepeat(std::uint32_t now);
    void send(std::size_t index, bool held);
    void updatePlayer(std::uint32_t now);
    void drawKeys() const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    common::Worker _worker;
    remotes::MacroPlayer _player{_worker};
    std::unique_ptr<::view::ListView> _list;
    remotes::Book _book;
    // Those of the book that have signals, then the ones of IR Copy.
    std::vector<remotes::Remote> _groups;
    quick_keys::KeySets _keys;
    bool _ready = false;
    Page _page  = Page::Keys;
    bool _dirty = true;

    std::size_t _edited = 0;
    std::size_t _group  = 0;
    std::string _header;

    // OK is sent when it goes up, because held it opens the sets.
    std::optional<std::uint32_t> _ok_since;
    // The arrow that is down, with its key.
    std::optional<std::size_t> _held;
    std::uint32_t _held_since = 0;
    // The key on which something is shown.
    std::size_t _active = 0;
    std::string _news;
    bool _lit             = false;
    std::uint32_t _lit_at = 0;
};
