/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "assistant_data.h"

#include <apps/common/audio/adpcm_clip.h>
#include <apps/common/connection/connection.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/text_view/text_view.h>
#include <apps/common/worker/worker.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace assistant {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD5E4FA,
    .surface    = 0xFFFFFF,
    .text       = 0x2F4A80,
    .secondary  = 0x6681B3,
    .accent     = 0x7FA6E8,
    .track      = 0xBBD0F2,
};

}  // namespace assistant

// Answers what is asked while OK is held, and does it when it can: lists, notes, alarms and timer. The sound goes to
// Gemini with the key of the user, once they have agreed.
class AppAssistant : public mooncake::AppAbility {
public:
    AppAssistant();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        // What is sent, to agree with.
        Consent,
        Talk,
        Listen,
        Wait,
        Reply,
        Options,
        Edit,
    };

    // Written by the web server task.
    struct Received {
        std::mutex mutex;
        assistant::Account account;
        bool ready = false;
    };

    // Made away from the main loop.
    struct Result {
        int status = 0;
        // Of a request that failed.
        const char* problem = nullptr;
        assistant::Reply reply;
        // One for each command, empty for those of the main loop.
        std::vector<std::string> lines;
        // The lists before the change.
        std::optional<lists::Lists> before;
        bool notSaved = false;
    };

    // How to go back.
    struct Undo {
        std::optional<lists::Lists> lists;
        std::vector<alarms::Alarm> alarms;
        std::vector<int> timers;

        bool empty() const
        {
            return !lists && alarms.empty() && timers.empty();
        }
    };

    void show(Page page);
    void showText(Page page, const std::string& header, const std::string& text, const std::string& hint);
    void updateConnection();

    void updateConsent(std::uint32_t now, input::KeyEvent event);
    void updateTalk(std::uint32_t now, input::KeyEvent event);
    void drawTalk(std::uint32_t now) const;
    void startListening();
    void updateListening(std::uint32_t now, input::KeyEvent event);
    void drawListening() const;
    void finishListening();
    void startWaiting();
    void updateWaiting(std::uint32_t now, input::KeyEvent event);
    void drawWaiting(std::uint32_t now) const;
    void send();
    void cancel();
    void finishWaiting(const Result& result);
    std::string apply(const assistant::Command& command);
    void showProblem(const char* problem, bool retry);
    void updateReply(std::uint32_t now, input::KeyEvent event);
    void undo();
    void refreshOptions();
    void updateOptions(std::uint32_t now, input::KeyEvent event);
    void startEditing();
    void updateEditing(std::uint32_t now, input::KeyEvent event);
    void stopEditing();

    std::uint32_t _theme_color = assistant::Theme.background;
    common::Connection _connection;
    common::Worker _worker;
    input::KeyManager _key_manager;
    assistant::Account _account;
    bool _agreed           = false;
    Page _page             = Page::Talk;
    std::uint32_t _used_at = 0;

    std::uint32_t _started_at = 0;
    std::uint32_t _drawn_at   = 0;
    std::optional<std::uint32_t> _released_at;
    // Opened by a button that is still down.
    bool _held = false;
    // Kept to send it again.
    std::shared_ptr<audio::AdpcmClip> _clip;
    std::shared_ptr<std::atomic<bool>> _cancelled;
    std::vector<assistant::Exchange> _exchanges;
    std::uint32_t _answered_at = 0;
    Undo _undo;
    bool _retry = false;

    std::unique_ptr<::view::TextView> _text;
    std::unique_ptr<::view::ListView> _list;
    bool _confirming = false;
    std::shared_ptr<Received> _received;
    std::string _address;
    bool _dirty = true;
};
