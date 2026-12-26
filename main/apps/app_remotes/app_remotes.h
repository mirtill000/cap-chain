/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "file_site.h"
#include "remote_book.h"
#include "view/status_view.h"
#include "view/theme.h"

#include <apps/app_settings/view/menu/menu_view.h>
#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/name_view/name_view.h>
#include <apps/common/worker/worker.h>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Extends IR Copy: named signals grouped by device, and macros.
class AppRemotes : public mooncake::AppAbility {
public:
    AppRemotes();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Home,
        Remote,
        EditRemote,
        EditButton,
        Macro,
        EditStep,
        PickRemote,
        PickButton,
        PickName,
        TypeName,
        Copy,
        Run,
        Confirm,
        Files,
    };

    using Action     = std::function<void()>;
    using NameAction = std::function<void(std::string name)>;

    // Indexes of the remote, button, macro or step shown; the rest depends on the page.
    struct PageState {
        Page page                           = Page::Home;
        std::size_t parent                  = 0;
        std::size_t child                   = 0;
        int selected                        = 0;
        std::string title                   = {};
        std::vector<std::string_view> names = {};
        std::vector<std::string> used       = {};
        NameAction onName                   = {};
        Action onConfirm                    = {};
    };

    struct Playback {
        std::vector<remotes::Step> steps;
        std::size_t index  = 0;
        bool loading       = false;
        bool visible       = false;
        std::uint32_t next = 0;
        std::string title;
    };

    PageState& page()
    {
        return _pages.back();
    }
    void open(PageState state);
    void back(std::size_t levels = 1);
    void showPage();
    void buildMenu();
    void buildHome();
    void buildRemote();
    void buildEditRemote();
    void buildEditButton();
    void buildMacro();
    void buildEditStep();
    void buildPickers();
    void addSection(std::string title);
    void addAction(std::string label, Action action, bool enabled = true);
    void addSignal(const remotes::Button& button);
    std::string_view keep(std::string text);

    void updateMenu(std::uint32_t now, input::KeyEvent event);
    void updateCopy(std::uint32_t now, input::KeyEvent event);
    void openFiles();
    void updateFiles(input::KeyEvent event);
    void drawFiles() const;
    void updatePlayback(std::uint32_t now);
    void updateRepeat(std::uint32_t now);

    void askName(std::vector<std::string_view> names, std::vector<std::string> used, NameAction onName);
    void typeName(std::string current, NameAction onName);
    void confirm(std::string title, Action onConfirm);
    void copySignal(std::size_t remote, std::optional<std::size_t> button, std::string name);
    void startListening();
    void storeCopiedSignal(IrRawSignal signal);
    void deleteButton(std::size_t remote, std::size_t button);
    void deleteRemote(std::size_t remote);
    void play(std::vector<remotes::Step> steps, std::string title, bool visible);
    void saveBook();
    void notify(std::string_view message, bool error = false);

    // User remotes, then the signals saved with IR Copy.
    const remotes::Remote& remoteAt(std::size_t index) const;
    std::size_t remoteCount() const;
    std::string signalName(std::size_t slot) const;
    bool hasSignals() const;

    std::uint32_t _theme_color = remotes::BackgroundColor;
    remotes::Book _book;
    remotes::Remote _copied;
    common::Worker _worker;
    common::Connection _connection;
    // Shared with the task of the web server.
    std::shared_ptr<remotes::FileSite> _site;
    std::string _site_address;
    std::string _site_news;
    input::KeyManager _key_manager;
    std::vector<PageState> _pages;

    std::unique_ptr<settings::view::MenuView> _menu;
    std::unique_ptr<::view::NameView> _name_view;
    std::unique_ptr<remotes::StatusView> _status_view;
    std::vector<settings::view::MenuSection> _sections;
    // Menu items only refer to their text.
    std::deque<std::string> _texts;
    // Slot of each menu item that sends a signal.
    std::vector<std::optional<std::size_t>> _item_slots;
    Action _pending_action;

    remotes::StatusContent _status;
    std::string _copy_name;
    std::optional<std::size_t> _copy_button;
    bool _listening            = false;
    std::uint32_t _copy_closes = 0;

    std::optional<Playback> _playback;
    std::optional<std::size_t> _held_slot;
    std::uint32_t _held_since = 0;
};
