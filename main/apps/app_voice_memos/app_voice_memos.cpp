/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_voice_memos.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_launcher/next_app.h>
#include <apps/common/audio/audio.h>
#include <apps/common/qr_view/qr_view.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using namespace voice_memos;

namespace {

constexpr char SavedKey[]         = "memo_url";
constexpr std::uint32_t RefreshMs = 200;
// About a second of sound read at a time, while another one is waiting.
constexpr std::uint32_t BlocksPerRead = 22;

enum MemoRow : std::size_t {
    PlayRow,
    SendRow,
    AddressRow,
    DeleteRow,
};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TimeFont{&font_noto_sans_semibold_32};

std::string titleOf(const Memo& memo)
{
    return "Memo " + std::to_string(memo.number);
}

}  // namespace

AppVoiceMemos::AppVoiceMemos()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Voice Memos";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_voice_memos);
    app_info.userData = &_theme_color;
}

void AppVoiceMemos::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppVoiceMemos::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _memos.clear();
    _endpoint = GetHAL().loadAppText(SavedKey);
    if (!isLocalEndpoint(_endpoint)) {
        _endpoint.clear();
    }
    _transfer     = std::make_shared<Transfer>();
    _list         = std::make_unique<::view::ListView>(Theme);
    _loaded       = false;
    _playing      = false;
    _reading      = false;
    _sending      = false;
    _record_first = launcher::takeOpenedByHold(getAppInfo().name);
    show(Page::List);
    loadList();
}

void AppVoiceMemos::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    _worker.poll();
    const auto event = _key_manager.update();
    switch (_page) {
        case Page::List:
            updateList(now, event);
            break;
        case Page::Record:
            screen_off::stayOn();
            alarms::service().hold();
            updateRecording(event);
            break;
        case Page::Save:
            drawProgress("Saving...");
            break;
        case Page::Memo:
            updateMemo(now, event);
            break;
        default:
            updateNetwork(event);
            break;
    }
}

void AppVoiceMemos::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    if (_page == Page::Record) {
        // Whatever closed the app, the recording is kept.
        save();
    }
    stopPlayback();
    leaveNetwork();
    _worker.detach();
    _transfer.reset();
    _menu.reset();
    _list.reset();
    std::vector<Memo>().swap(_memos);
    ::view::getToastManager().clear();
}

/* ---------------------------------- Lists --------------------------------- */

void AppVoiceMemos::loadList()
{
    auto memos = std::make_shared<std::vector<Memo>>();
    _worker.post(
        [memos]() {
            *memos = listMemos();
            return true;
        },
        [this, memos](bool) {
            _memos  = std::move(*memos);
            _loaded = true;
            refresh();
            if (std::exchange(_record_first, false) && _page == Page::List) {
                startRecording();
            }
        });
}

void AppVoiceMemos::show(Page page)
{
    _page       = page;
    _confirming = false;
    _dirty      = true;
    if (page == Page::Memo && _menu == nullptr) {
        _menu = std::make_unique<::view::ListView>(Theme);
    } else if (page == Page::List) {
        _menu.reset();
        _list->redraw();
    }
    if (_menu != nullptr) {
        _menu->redraw();
    }
    refresh();
}

void AppVoiceMemos::refresh()
{
    _refreshed_at = GetHAL().millis();
    if (_page == Page::Memo) {
        const std::uint32_t rate = GetHAL().getAudioSampleRate();
        const auto read          = static_cast<std::size_t>(_next_block) * audio::AdpcmBlockSamples;
        const auto played        = static_cast<std::uint32_t>((read - std::min(read, audio::pcm_remaining())) / rate);
        std::vector<::view::ListRow> rows(4);
        rows[PlayRow] = {_playing ? "Stop" : "Play",
                         (_playing ? durationText(std::min(played, _memo.seconds)) + " of " : std::string()) +
                             durationText(_memo.seconds),
                         -1};
        rows[SendRow]    = {"Send", _endpoint.empty() ? "Set the address first" : "To your computer", -1};
        rows[AddressRow] = {"Address", _endpoint.empty() ? "Write it with a phone" : _endpoint.substr(7), -1};
        rows[DeleteRow]  = {_confirming ? "Delete?" : "Delete", _confirming ? "OK again to delete" : "Forever", -1};
        _menu->setHeader(titleOf(_memo), _playing);
        _menu->setRows(std::move(rows));
        return;
    }
    std::vector<::view::ListRow> rows;
    if (_loaded) {
        rows.push_back({"New memo", nextNumber(_memos) == 0 ? "Too many memos" : "Up to 5 minutes", -1});
        for (const auto& memo : _memos) {
            rows.push_back(
                {titleOf(memo), durationText(memo.seconds) + (memo.date.empty() ? "" : ", " + memo.date), -1});
        }
    }
    _list->setHeader("Voice Memos", false);
    _list->setMessage("Reading...");
    _list->setRows(std::move(rows));
}

void AppVoiceMemos::startRecording()
{
    if (nextNumber(_memos) == 0) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    } else if (GetHAL().startMemoCapture()) {
        _page = Page::Record;
        drawRecording();
    } else {
        notify("Cannot record", true);
    }
}

void AppVoiceMemos::updateList(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed && _loaded) {
        const std::size_t row = _list->selected();
        if (row > 0) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _memo = _memos[row - 1];
            show(Page::Memo);
            return;
        }
        startRecording();
        if (_page == Page::Record) {
            return;
        }
    } else {
        _list->handleInput(event);
    }
    if (::view::getToastManager().update(now)) {
        _list->redraw();
    }
    _list->update(now);
}

/* -------------------------------- Recording ------------------------------- */

void AppVoiceMemos::updateRecording(input::KeyEvent event)
{
    // The red button also keeps the recording: it can be deleted later.
    if (event == input::KeyEvent::OkPressed || event == input::KeyEvent::Home || !GetHAL().memoCapture().running) {
        save();
        return;
    }
    drawRecording();
}

void AppVoiceMemos::save()
{
    const bool broken = GetHAL().memoCapture().failed;
    const auto clip   = GetHAL().finishMemoCapture();
    const int number  = nextNumber(_memos);
    if (clip == nullptr) {
        show(Page::List);
        notify(broken ? "Microphone error" : "Too short", true);
        return;
    }
    _transfer->progress = 0;
    show(Page::Save);
    _worker.post([clip, number, transfer = _transfer]() { return saveMemo(*clip, number, transfer->progress); },
                 [this, broken](bool saved) {
                     show(Page::List);
                     audio::play_ui_sfx(saved ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
                     if (!saved) {
                         notify("Not saved", true);
                     } else if (broken) {
                         notify("Saved until the error", true);
                     }
                     loadList();
                 });
}

void AppVoiceMemos::drawRecording() const
{
    const MemoCapture capture = GetHAL().memoCapture();
    auto& canvas              = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    gfx::fillSmoothRoundRect(canvas, 20, 34, 200, 96, 24, Theme.surface);
    constexpr int Pitch = 20;
    const int points    = static_cast<int>(capture.waveform.size());
    for (int point = 0; point < points; ++point) {
        const int height = 12 + capture.waveform[static_cast<std::size_t>(point)] * 60 / 255;
        const int x      = 120 + (point * 2 - points + 1) * Pitch / 2;
        gfx::fillSmoothRoundRect(canvas, x - 5, 82 - height / 2, 10, height, 5, Theme.accent);
    }
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TimeFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(durationText(capture.seconds).c_str(), 120, 162);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(("OK to stop, up to " + durationText(capture.maximumSeconds)).c_str(), 120, 204);
    GetHAL().presentGfx();
}

void AppVoiceMemos::drawProgress(const char* title) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(title, 120, 92);
    gfx::fillSmoothRoundRect(canvas, 28, 120, 184, 20, 10, Theme.track);
    const int width = std::clamp(_transfer->progress.load(), 0, 100) * 184 / 100;
    if (width > 2) {
        gfx::fillSmoothRoundRect(canvas, 28, 120, std::max(width, 20), 20, 10, Theme.accent);
    }
    GetHAL().presentGfx();
}

/* ----------------------------------- Memo --------------------------------- */

void AppVoiceMemos::updateMemo(std::uint32_t now, input::KeyEvent event)
{
    if (_playing) {
        feedPlayback();
    }
    if (now - _refreshed_at >= RefreshMs) {
        refresh();
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        stopPlayback();
        show(Page::List);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        switch (_menu->selected()) {
            case PlayRow:
                if (_playing) {
                    stopPlayback();
                } else {
                    startPlayback();
                }
                break;
            case SendRow:
            case AddressRow:
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                stopPlayback();
                _address.clear();
                _connection.start();
                show(_menu->selected() == SendRow && !_endpoint.empty() ? Page::Send : Page::SetUp);
                return;
            default:
                if (!_confirming) {
                    audio::play_ui_sfx(audio::UiSfx::Confirm);
                    _confirming = true;
                    break;
                }
                remove();
                return;
        }
        refresh();
    } else if (_menu->handleInput(event)) {
        _confirming = false;
        refresh();
    }
    if (::view::getToastManager().update(now)) {
        _menu->redraw();
    }
    _menu->update(now);
}

void AppVoiceMemos::remove()
{
    stopPlayback();
    _loaded = false;
    show(Page::List);
    _worker.post([number = _memo.number]() { return deleteMemo(number); },
                 [this](bool deleted) {
                     if (!deleted) {
                         notify("Not deleted", true);
                     }
                     loadList();
                 });
}

void AppVoiceMemos::startPlayback()
{
    audio::stop_pcm();
    _playing    = true;
    _read_all   = false;
    _next_block = 0;
    feedPlayback();
}

void AppVoiceMemos::stopPlayback()
{
    if (std::exchange(_playing, false)) {
        audio::stop_pcm();
    }
}

void AppVoiceMemos::feedPlayback()
{
    const std::size_t waiting = audio::pcm_remaining();
    if (_read_all) {
        _playing = waiting > 0;
        return;
    }
    if (_reading || waiting >= BlocksPerRead * audio::AdpcmBlockSamples) {
        return;
    }
    _reading     = true;
    auto samples = std::make_shared<std::vector<std::int16_t>>();
    _worker.post([samples, number = _memo.number,
                  block = _next_block]() { return readMemo(number, block, BlocksPerRead, *samples); },
                 [this, samples, number = _memo.number, block = _next_block](bool read) {
                     _reading = false;
                     // Stopped, or started again, meanwhile.
                     if (!_playing || number != _memo.number || block != _next_block) {
                         return;
                     }
                     if (!read) {
                         _read_all = true;
                         if (block == 0) {
                             _playing = false;
                             notify("Cannot play", true);
                         }
                         return;
                     }
                     audio::append_pcm(*samples);
                     _next_block += static_cast<std::uint32_t>(samples->size() / audio::AdpcmBlockSamples);
                 });
}

/* --------------------------------- Network -------------------------------- */

void AppVoiceMemos::updateNetwork(input::KeyEvent event)
{
    using State        = common::Connection::State;
    const State before = _connection.state();
    const State state  = _connection.update();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        leaveNetwork();
        show(Page::Memo);
        return;
    }
    if (state != before) {
        _dirty = true;
        if (state == State::Failed) {
            GetHAL().stopWebForm();
            _address.clear();
        }
    }
    if (event == input::KeyEvent::OkPressed && stopped && !_sending) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _connection.start();
        _dirty = true;
    }

    if (_page == Page::Send) {
        if (state == State::Connected && !_sending) {
            _sending = true;
            // Not shared with an upload that was cancelled.
            _transfer = std::make_shared<Transfer>();
            _worker.post(
                [transfer = _transfer, number = _memo.number, url = _endpoint]() {
                    return GetHAL().httpUpload(url, memoPath(number), "memo-" + std::to_string(number) + ".wav",
                                               transfer->progress, transfer->cancelled);
                },
                [this, transfer = _transfer](bool sent) {
                    if (transfer != _transfer || _page != Page::Send) {
                        return;
                    }
                    leaveNetwork();
                    show(Page::Memo);
                    audio::play_ui_sfx(sent ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
                    notify(sent ? "Sent" : "Not sent", !sent);
                });
        }
        if (_sending) {
            drawProgress("Sending...");
            return;
        }
    } else {
        if (state == State::Connected && _address.empty()) {
            // The address arrives shortly after the connection.
            _address = GetHAL().startWebForm(formPage(_endpoint),
                                             [transfer = _transfer, endpoint = _endpoint](const std::string& body) {
                                                 std::string changed = endpoint;
                                                 const bool success  = applyForm(body, changed);
                                                 if (success) {
                                                     std::lock_guard<std::mutex> lock(transfer->mutex);
                                                     transfer->endpoint = changed;
                                                 }
                                                 return answerPage(success);
                                             });
            _dirty   = _dirty || !_address.empty();
        }
        std::optional<std::string> endpoint;
        {
            std::lock_guard<std::mutex> lock(_transfer->mutex);
            endpoint = std::exchange(_transfer->endpoint, std::nullopt);
        }
        if (endpoint) {
            _endpoint        = *endpoint;
            const bool saved = GetHAL().saveAppText(SavedKey, _endpoint);
            leaveNetwork();
            show(Page::Memo);
            audio::play_ui_sfx(saved ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
            notify(saved ? "Saved" : "Not saved", !saved);
            return;
        }
    }
    if (std::exchange(_dirty, false)) {
        ::view::drawQrPage(Theme, _address, _address.empty() ? _connection.message() : "Scan to edit",
                           _address.empty() ? (stopped ? "OK to retry" : "") : "Same Wi-Fi as this device");
        GetHAL().presentGfx();
    }
}

void AppVoiceMemos::leaveNetwork()
{
    if (_transfer != nullptr) {
        _transfer->cancelled = true;
        _transfer            = std::make_shared<Transfer>();
    }
    _sending = false;
    GetHAL().stopWebForm();
    _connection.stop();
}

void AppVoiceMemos::notify(const char* message, bool error)
{
    ::view::pop_a_toast(message, error ? ::view::ToastType::Error : ::view::ToastType::Success);
}
