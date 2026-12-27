/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_universal.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/app_remotes/ir_file.h>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using namespace universal;

namespace {

// Between two codes, for the device to tell them apart.
constexpr std::uint32_t CodeGapMs = 80;

// "Power", then "Power 2" when it is taken.
template <typename Items>
std::string freeName(std::string_view name, const Items& items)
{
    std::string candidate(name);
    for (int number = 2;
         std::any_of(items.begin(), items.end(), [&candidate](const auto& item) { return item.name == candidate; });
         ++number) {
        candidate = std::string(name) + " " + std::to_string(number);
    }
    return candidate;
}

}  // namespace

AppUniversal::AppUniversal()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Universal Remote";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_universal);
    app_info.userData = &_theme_color;
}

void AppUniversal::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppUniversal::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    auto& hal = GetHAL();
    if (!hal.setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    if (!hal.setIrPowerEnabled(true) || !hal.beginIrRaw()) {
        mclog::tagError(getAppInfo().name, "failed to initialize raw IR");
        hal.setIrPowerEnabled(false);
        close();
        return;
    }
    hal.gfxCanvas().fillScreen(Theme.background);
    hal.presentGfx();
    _key_manager = {};
    _category    = 0;
    _button      = 0;
    _page        = Page::Wait;
    checkFiles();
}

void AppUniversal::onRunning()
{
    const auto event = _key_manager.update();
    _worker.poll();
    const std::uint32_t now = GetHAL().millis();
    switch (_page) {
        case Page::Wait:
            break;
        case Page::Download:
            updateDownload(event);
            break;
        case Page::Categories:
            updateCategories(event);
            break;
        case Page::Buttons:
            updateButtons(event);
            break;
        case Page::Sending:
            // OK is pressed as soon as the device answers.
            screen_off::stayOn();
            updateSending(now, event);
            break;
        case Page::Found:
            updateFound(event);
            break;
        case Page::PickRemote:
            updatePickRemote(event);
            break;
    }

    if (_grid != nullptr) {
        _grid->update(now);
    } else if (_progress != nullptr) {
        _progress->update(now);
    } else if (_list != nullptr) {
        auto& toasts = ::view::getToastManager();
        if (toasts.update(now) || toasts.hasPending()) {
            _list->redraw();
        }
        _list->update(now);
    }
}

void AppUniversal::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _worker.detach();
    _connection.stop();
    _downloading = false;
    // At most the rest of one code.
    while (*_transmitting) {
        GetHAL().delay(5);
    }
    _list.reset();
    _grid.reset();
    _progress.reset();
    _library.reset();
    ::view::getToastManager().clear();
    GetHAL().endIrRaw();
    GetHAL().setIrPowerEnabled(false);
}

void AppUniversal::show(Page page)
{
    _page = page;
    _list.reset();
    _grid.reset();
    _progress.reset();
    switch (page) {
        case Page::Wait:
            break;
        case Page::Download:
        case Page::Sending:
            _progress = std::make_unique<ProgressView>();
            break;
        case Page::Categories: {
            _library.reset();
            _list = std::make_unique<::view::ListView>(Theme);
            std::vector<::view::ListRow> rows;
            for (const auto& category : Categories) {
                rows.push_back({std::string(category.title), std::string(category.detail), -1});
            }
            _list->setHeader("Universal", false);
            _list->setRows(std::move(rows));
            _list->select(_category);
            break;
        }
        case Page::Buttons: {
            std::vector<GridButton> buttons;
            const auto& category = Categories[_category];
            for (std::size_t index = 0; index < category.buttons.size(); ++index) {
                const auto& button = category.buttons[index];
                if (!button.code.empty()) {
                    buttons.push_back({std::string(button.label), button.color, _library->codes[index].size()});
                }
            }
            _grid = std::make_unique<ButtonGrid>(std::string(category.title), std::move(buttons), _button);
            break;
        }
        case Page::Found:
            _list = std::make_unique<::view::ListView>(Theme);
            _list->setHeader("Code " + std::to_string(_code + 1) + " of " + std::to_string(codeCount()), false);
            _list->setRows({{"Save", "As " + buttonLabel() + " in Remotes", -1},
                            {"Send again", "The same code", -1},
                            {_finished ? "Start over" : "Continue",
                             _finished ? "From the first code" : "From the next code", -1}});
            break;
        case Page::PickRemote:
            _list = std::make_unique<::view::ListView>(Theme);
            _list->setHeader("Save " + buttonLabel() + " in", true);
            _list->setMessage("Loading...");
            break;
    }
}

/* -------------------------------- Database -------------------------------- */

void AppUniversal::checkFiles()
{
    auto missing = std::make_shared<std::vector<std::size_t>>();
    _worker.post(
        [missing]() {
            for (std::size_t index = 0; index < Categories.size(); ++index) {
                if (!isStored(Categories[index])) {
                    missing->push_back(index);
                }
            }
            return missing->empty();
        },
        [this, missing](bool complete) {
            _missing = std::move(*missing);
            _error.clear();
            show(complete ? Page::Categories : Page::Download);
            if (!complete) {
                showDownload();
            }
        });
}

void AppUniversal::startDownload()
{
    _downloaded  = 0;
    _downloading = true;
    _error.clear();
    _connection.start();
    showDownload();
}

void AppUniversal::downloadNext()
{
    _worker.post([index = _missing[_downloaded]]() { return download(Categories[index]); },
                 [this](bool success) {
                     if (!success) {
                         stopDownload("No answer");
                         return;
                     }
                     if (++_downloaded < _missing.size()) {
                         showDownload();
                         return;
                     }
                     _connection.stop();
                     _downloading = false;
                     audio::play_ui_sfx(audio::UiSfx::Confirm);
                     show(Page::Categories);
                 });
}

void AppUniversal::stopDownload(std::string error)
{
    _worker.detach();
    _connection.stop();
    _downloading = false;
    // The files already saved are not downloaded again.
    _missing.erase(_missing.begin(), _missing.begin() + static_cast<std::ptrdiff_t>(_downloaded));
    _downloaded = 0;
    _error      = std::move(error);
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    showDownload();
}

void AppUniversal::showDownload()
{
    ProgressContent content;
    if (_downloading) {
        const bool connected = _connection.state() == common::Connection::State::Connected;
        content.title        = connected ? "Downloading" : "Connecting";
        content.detail       = connected ? std::string(Categories[_missing[_downloaded]].title) : "";
        content.step         = static_cast<int>(_downloaded);
        content.steps        = static_cast<int>(_missing.size());
    } else if (!_error.empty()) {
        content.sign   = ProgressContent::Sign::Failed;
        content.title  = _error;
        content.detail = "OK to retry";
        content.hint   = "Codes: Unleashed";
    } else {
        std::size_t size = 0;
        for (const auto index : _missing) {
            size += Categories[index].size;
        }
        content.title  = "Get the codes";
        content.detail = "OK to download " + std::to_string((size + 999) / 1000) + " kB";
        content.hint   = "Codes: Unleashed";
    }
    _progress->setContent(std::move(content));
}

void AppUniversal::updateDownload(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (!_downloading) {
        if (event == input::KeyEvent::OkPressed) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            startDownload();
        }
        return;
    }
    const auto before = _connection.state();
    const auto state  = _connection.update();
    if (state == common::Connection::State::NotSetUp || state == common::Connection::State::Failed) {
        stopDownload(_connection.message());
        return;
    }
    if (state != before) {
        showDownload();
    }
    if (state == common::Connection::State::Connected && !_worker.busy()) {
        downloadNext();
    }
}

/* ---------------------------------- Codes --------------------------------- */

void AppUniversal::updateCategories(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
    } else if (_worker.busy()) {
        return;
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        openCategory();
    } else {
        _list->handleInput(event);
    }
}

void AppUniversal::openCategory()
{
    _category    = _list->selected();
    auto library = std::make_shared<CodeLibrary>();
    _list->setHeader("Loading...", true);
    _worker.post([library, index = _category]() { return load(Categories[index], *library); },
                 [this, library](bool loaded) {
                     if (!loaded) {
                         // The damaged file is gone: ask to download it again.
                         checkFiles();
                         return;
                     }
                     _library = library;
                     _button  = 0;
                     show(Page::Buttons);
                 });
}

void AppUniversal::updateButtons(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Categories);
        return;
    }
    if (event != input::KeyEvent::OkPressed) {
        _grid->handleInput(event);
        return;
    }
    _button = _grid->selected();
    // The last code of a run that was just stopped can still be leaving.
    if (codeCount() == 0 || _worker.busy()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    ::view::getToastManager().clear();
    show(Page::Sending);
    _paused   = false;
    _finished = false;
    send(0);
}

void AppUniversal::send(std::size_t code)
{
    _code          = code;
    *_transmitting = true;
    _progress->pulse(GetHAL().millis());
    showSending();
    _worker.post(
        [library = _library, lines = _library->codes[_button][code], transmitting = _transmitting]() {
            IrRawSignal signal;
            const bool sent = remotes::readIrSignal(lines, signal) &&
                              GetHAL().sendIrRaw(remotes::withRequiredRepeats(std::move(signal)));
            *transmitting = false;
            return sent;
        },
        [this](bool sent) {
            _next_at = GetHAL().millis() + CodeGapMs;
            if (!sent) {
                _paused = true;
                audio::play_ui_sfx(audio::UiSfx::Boundary);
                ::view::pop_a_toast("Not sent", ::view::ToastType::Error);
                if (_page == Page::Sending) {
                    showSending();
                }
            }
        });
}

void AppUniversal::showSending()
{
    ProgressContent content;
    content.sign   = _paused ? ProgressContent::Sign::Paused : ProgressContent::Sign::Sending;
    content.title  = _finished ? "All sent" : buttonLabel();
    content.detail = std::to_string(_code + 1) + " of " + std::to_string(codeCount());
    content.hint   = _paused ? "PREV / NEXT to find it" : "OK when it answers";
    content.step   = static_cast<int>(_code) + 1;
    content.steps  = static_cast<int>(codeCount());
    _progress->setContent(std::move(content));
}

void AppUniversal::updateSending(std::uint32_t now, input::KeyEvent event)
{
    using input::KeyEvent;
    if (event == KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        ::view::getToastManager().clear();
        show(Page::Buttons);
        return;
    }
    const bool next     = event == KeyEvent::Next || event == KeyEvent::NextRepeat;
    const bool previous = event == KeyEvent::Previous || event == KeyEvent::PreviousRepeat;
    if (!_paused) {
        if (next || previous || event == KeyEvent::OkPressed) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _paused = true;
            showSending();
        } else if (!_worker.busy() && static_cast<std::int32_t>(now - _next_at) >= 0) {
            if (_code + 1 < codeCount()) {
                send(_code + 1);
            } else {
                _paused   = true;
                _finished = true;
                showSending();
            }
        }
        return;
    }
    if (_worker.busy()) {
        return;
    }
    if (event == KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        show(Page::Found);
    } else if ((next && _code + 1 < codeCount()) || (previous && _code > 0)) {
        _finished = false;
        send(next ? _code + 1 : _code - 1);
    } else if (event == KeyEvent::Next || event == KeyEvent::Previous) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
}

void AppUniversal::updateFound(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Sending);
        showSending();
    } else if (event != input::KeyEvent::OkPressed) {
        _list->handleInput(event);
    } else if (_list->selected() == 0) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        openRemotes();
    } else if (_list->selected() == 1) {
        show(Page::Sending);
        send(_code);
    } else {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        const std::size_t code = _finished ? 0 : _code + 1;
        show(Page::Sending);
        _paused   = code >= codeCount();
        _finished = _paused;
        if (_paused) {
            showSending();
        } else {
            send(code);
        }
    }
}

/* ---------------------------------- Save ---------------------------------- */

void AppUniversal::openRemotes()
{
    show(Page::PickRemote);
    auto book = std::make_shared<remotes::Book>();
    _worker.post([book]() { return remotes::loadBook(*book) != remotes::LoadResult::Damaged; },
                 [this, book](bool) {
                     if (_page != Page::PickRemote) {
                         return;
                     }
                     const bool room = remotes::findFreeSlot(*book).has_value();
                     _remotes.clear();
                     _new_remote = room && book->remotes.size() < remotes::MaximumRemotes;
                     std::vector<::view::ListRow> rows;
                     if (_new_remote) {
                         rows.push_back({"New remote", freeName(Categories[_category].remote, book->remotes), -1});
                     }
                     for (std::size_t index = 0; room && index < book->remotes.size(); ++index) {
                         const auto& remote = book->remotes[index];
                         if (remote.buttons.size() < remotes::MaximumButtons) {
                             _remotes.push_back(index);
                             rows.push_back({remote.name,
                                             std::to_string(remote.buttons.size()) +
                                                 (remote.buttons.size() == 1 ? " button" : " buttons"),
                                             -1});
                         }
                     }
                     _list->setHeader("Save " + buttonLabel() + " in", false);
                     _list->setMessage("Remotes is full");
                     _list->setRows(std::move(rows));
                 });
}

void AppUniversal::updatePickRemote(input::KeyEvent event)
{
    if (_worker.busy()) {
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Found);
    } else if (event != input::KeyEvent::OkPressed) {
        _list->handleInput(event);
    } else if (const std::size_t row = _list->selected(); _new_remote && row == 0) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        saveCode(std::nullopt);
    } else if (const std::size_t remote = row - (_new_remote ? 1 : 0); remote < _remotes.size()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        saveCode(_remotes[remote]);
    }
}

void AppUniversal::saveCode(std::optional<std::size_t> remote)
{
    auto name = std::make_shared<std::string>();
    _worker.post(
        [remote, name, library = _library, lines = _library->codes[_button][_code], label = buttonLabel(),
         category = _category]() {
            remotes::Book book;
            IrRawSignal signal;
            if (remotes::loadBook(book) == remotes::LoadResult::Damaged || !remotes::readIrSignal(lines, signal)) {
                return false;
            }
            const auto slot = remotes::findFreeSlot(book);
            if (!remote.has_value()) {
                book.remotes.push_back({freeName(Categories[category].remote, book.remotes), {}});
            }
            const std::size_t index = remote.value_or(book.remotes.size() - 1);
            if (!slot.has_value() || index >= book.remotes.size() || !GetHAL().saveIrRawSignal(*slot, signal)) {
                return false;
            }
            auto& chosen = book.remotes[index];
            chosen.buttons.push_back({freeName(label, chosen.buttons), *slot});
            *name = chosen.name;
            if (!remotes::saveBook(book)) {
                GetHAL().removeIrRawSignal(*slot);
                return false;
            }
            return true;
        },
        [this, name](bool saved) {
            if (!saved) {
                audio::play_ui_sfx(audio::UiSfx::Boundary);
                ::view::pop_a_toast("Not saved", ::view::ToastType::Error);
                show(Page::Found);
                return;
            }
            // The next button of the same device.
            show(Page::Buttons);
            ::view::pop_a_toast("Saved in " + *name, ::view::ToastType::Success);
        });
}

std::string AppUniversal::buttonLabel() const
{
    return std::string(Categories[_category].buttons[_button].label);
}

std::size_t AppUniversal::codeCount() const
{
    return _library->codes[_button].size();
}
