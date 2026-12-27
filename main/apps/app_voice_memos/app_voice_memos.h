/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "memo_data.h"

#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/worker/worker.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace voice_memos {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xFBDED6,
    .surface    = 0xFFFAF8,
    .text       = 0x8C3F2F,
    .secondary  = 0xBC7868,
    .accent     = 0xEF8F78,
    .track      = 0xF3C6BA,
};

}  // namespace voice_memos

// Recordings of some minutes, kept in the storage and sent to a computer of the local network.
class AppVoiceMemos : public mooncake::AppAbility {
public:
    AppVoiceMemos();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        List,
        Record,
        Save,
        Memo,
        SetUp,
        Send,
    };

    // Shared with other tasks.
    struct Transfer {
        std::atomic<int> progress{0};
        std::atomic<bool> cancelled{false};
        std::mutex mutex;
        std::optional<std::string> endpoint;
    };

    void loadList();
    void show(Page page);
    void refresh();
    void startRecording();
    void updateList(std::uint32_t now, input::KeyEvent event);
    void updateRecording(input::KeyEvent event);
    void updateMemo(std::uint32_t now, input::KeyEvent event);
    void updateNetwork(input::KeyEvent event);
    void save();
    void remove();
    void startPlayback();
    void stopPlayback();
    void feedPlayback();
    void leaveNetwork();

    void drawRecording() const;
    void drawProgress(const char* title) const;
    void notify(const char* message, bool error);

    std::uint32_t _theme_color = voice_memos::Theme.background;
    std::unique_ptr<::view::ListView> _list;
    std::unique_ptr<::view::ListView> _menu;
    input::KeyManager _key_manager;
    common::Worker _worker;
    common::Connection _connection;
    std::shared_ptr<Transfer> _transfer;
    std::vector<voice_memos::Memo> _memos;
    voice_memos::Memo _memo;
    std::string _endpoint;
    std::string _address;
    Page _page   = Page::List;
    bool _loaded = false;
    // Opened by a button that stays down: as soon as the list is known.
    bool _record_first          = false;
    bool _dirty                 = true;
    bool _confirming            = false;
    bool _playing               = false;
    bool _reading               = false;
    bool _read_all              = false;
    bool _sending               = false;
    std::uint32_t _next_block   = 0;
    std::uint32_t _refreshed_at = 0;
};
