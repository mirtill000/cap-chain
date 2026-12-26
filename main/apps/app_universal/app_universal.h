/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "code_library.h"
#include "view/button_grid.h"
#include "view/progress_view.h"
#include "view/theme.h"

#include <apps/app_remotes/remote_book.h>
#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>
#include <vector>

// Sends all the known codes of a button, one after the other, until the device answers.
class AppUniversal : public mooncake::AppAbility {
public:
    AppUniversal();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Wait,
        Download,
        Categories,
        Buttons,
        Sending,
        Found,
        PickRemote,
    };

    void show(Page page);
    void updateDownload(input::KeyEvent event);
    void updateCategories(input::KeyEvent event);
    void updateButtons(input::KeyEvent event);
    void updateSending(std::uint32_t now, input::KeyEvent event);
    void updateFound(input::KeyEvent event);
    void updatePickRemote(input::KeyEvent event);

    void checkFiles();
    void startDownload();
    void downloadNext();
    void stopDownload(std::string error);
    void showDownload();
    void openCategory();
    void send(std::size_t code);
    void showSending();
    void openRemotes();
    void saveCode(std::optional<std::size_t> remote);
    std::string buttonLabel() const;
    std::size_t codeCount() const;

    std::uint32_t _theme_color = universal::Theme.background;
    input::KeyManager _key_manager;
    common::Worker _worker;
    common::Connection _connection;
    Page _page = Page::Wait;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<universal::ButtonGrid> _grid;
    std::unique_ptr<universal::ProgressView> _progress;

    // Indexes of the files to download, and how many are done.
    std::vector<std::size_t> _missing;
    std::size_t _downloaded = 0;
    bool _downloading       = false;
    std::string _error;

    std::size_t _category = 0;
    std::shared_ptr<universal::CodeLibrary> _library;
    std::size_t _button = 0;
    // The last code sent.
    std::size_t _code      = 0;
    bool _paused           = false;
    bool _finished         = false;
    std::uint32_t _next_at = 0;
    // Shared with the task that sends.
    std::shared_ptr<std::atomic<bool>> _transmitting = std::make_shared<std::atomic<bool>>(false);

    // Remotes that still have room.
    std::vector<std::size_t> _remotes;
    bool _new_remote = false;
};
