/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lists.h"

#include "list_store.h"

#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/qr_view/qr_view.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>
#include <vector>

using lists::Kind;
using lists::Theme;

namespace {

// Rows of the first page.
constexpr std::size_t NotesRow = lists::KindCount;
constexpr std::size_t PhoneRow = lists::KindCount + 1;

std::string countText(std::size_t count, const char* one, const char* many, const char* none)
{
    return count == 0 ? none : std::to_string(count) + " " + (count == 1 ? one : many);
}

void notify(const char* message, bool error)
{
    ::view::pop_a_toast(message, error ? ::view::ToastType::Error : ::view::ToastType::Success);
}

}  // namespace

AppLists::AppLists()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Lists";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_lists);
    app_info.userData = &_theme_color;
}

void AppLists::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLists::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _lists       = {};
    _loaded      = false;
    show(Page::Home);
    auto loaded = std::make_shared<lists::Lists>();
    _worker.post(
        [loaded]() {
            *loaded = lists::load();
            return true;
        },
        [this, loaded](bool) {
            _lists  = std::move(*loaded);
            _loaded = true;
            refresh();
        });
}

void AppLists::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    _worker.poll();
    const auto event = _key_manager.update();
    if (_page == Page::Edit) {
        updateEditing(now, event);
    } else if (_page == Page::Note) {
        updateNote(now, event);
    } else {
        updateList(now, event);
    }
}

void AppLists::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().stopWebForm();
    _connection.stop();
    _received.reset();
    // What is being saved is still saved.
    _worker.detach();
    _list.reset();
    _text.reset();
    _lists = {};
    ::view::getToastManager().clear();
}

void AppLists::save()
{
    _worker.post([copy = _lists]() { return lists::save(copy); },
                 [](bool saved) {
                     if (!saved) {
                         audio::play_ui_sfx(audio::UiSfx::Boundary);
                         notify("Not saved", true);
                     }
                 });
}

/* ---------------------------------- Lists --------------------------------- */

void AppLists::show(Page page, std::size_t selected)
{
    _page       = page;
    _confirming = false;
    _text.reset();
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
    _list->select(selected);
}

void AppLists::refresh()
{
    std::vector<::view::ListRow> rows;
    std::string header = "Lists";
    _list->setMessage(_loaded ? "Nothing yet" : "Reading...");
    if (_page == Page::Home && _loaded) {
        rows.push_back({lists::kindName(Kind::Shopping),
                        countText(lists::openCount(_lists.of(Kind::Shopping)), "to buy", "to buy", "Nothing to buy"),
                        -1});
        rows.push_back({lists::kindName(Kind::ToDo),
                        countText(lists::openCount(_lists.of(Kind::ToDo)), "to do", "to do", "All done"), -1});
        rows.push_back({"Notes", countText(_lists.notes.size(), "note", "notes", "None yet"), -1});
        rows.push_back({"Write", "With your phone", -1});
    } else if (_page == Page::Items) {
        const auto& items = _lists.of(_kind);
        header            = lists::kindName(_kind);
        for (const auto& item : items) {
            rows.push_back({item.text, "", -1, item.done ? ::view::ListMark::Done : ::view::ListMark::Open});
        }
        if (lists::openCount(items) < items.size()) {
            rows.push_back({"Remove done", countText(items.size() - lists::openCount(items), "item", "items", ""), -1});
        }
    } else if (_page == Page::Notes) {
        header = "Notes";
        for (const auto& note : _lists.notes) {
            const std::string title = lists::noteTitle(note);
            rows.push_back({title, title.size() < note.size() ? note.substr(title.size() + 1) : "", -1});
        }
    }
    _list->setHeader(std::move(header), false);
    _list->setRows(std::move(rows));
}

void AppLists::updateList(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page == Page::Home) {
            close();
            return;
        }
        goBack();
    } else if (event == input::KeyEvent::OkPressed && _loaded) {
        choose();
        if (_list == nullptr || _page == Page::Edit || _page == Page::Note) {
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

void AppLists::goBack()
{
    show(Page::Home, _page == Page::Notes ? NotesRow : static_cast<std::size_t>(_kind));
}

void AppLists::choose()
{
    const std::size_t row = _list->selected();
    if (_page == Page::Home) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (row == PhoneRow) {
            startEditing();
        } else if (row == NotesRow) {
            show(Page::Notes);
        } else {
            _kind = static_cast<Kind>(row);
            // Not while it is shown: a row would move away from the selector.
            lists::sortItems(_lists.of(_kind));
            show(Page::Items);
        }
    } else if (_page == Page::Items) {
        chooseItem();
    } else if (row < _lists.notes.size()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _note       = row;
        _page       = Page::Note;
        _confirming = false;
        _text       = std::make_unique<::view::TextView>(Theme);
        _text->show("Note", _lists.notes[_note], "OK to delete");
    }
}

void AppLists::chooseItem()
{
    auto& items           = _lists.of(_kind);
    const std::size_t row = _list->selected();
    if (row < items.size()) {
        items[row].done = !items[row].done;
        audio::play_ui_sfx(items[row].done ? audio::UiSfx::Confirm : audio::UiSfx::Back);
        refresh();
    } else if (!items.empty()) {
        lists::removeDone(items);
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        show(Page::Items);
    } else {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    save();
}

/* ---------------------------------- Note ---------------------------------- */

void AppLists::updateNote(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Notes, _note);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_confirming) {
            _lists.notes.erase(_lists.notes.begin() + static_cast<std::ptrdiff_t>(_note));
            show(Page::Notes, _note);
            save();
            return;
        }
        _confirming = true;
        _text->setHint("OK again to delete");
    } else if (event == input::KeyEvent::Previous || event == input::KeyEvent::Next) {
        _confirming = false;
        _text->setHint("OK to delete");
        _text->handleInput(event);
    } else {
        _text->handleInput(event);
    }
    if (::view::getToastManager().update(now)) {
        _text->redraw();
    }
    _text->update(now);
}

/* ---------------------------------- Edit ---------------------------------- */

void AppLists::startEditing()
{
    _page = Page::Edit;
    _address.clear();
    _received.reset();
    _dirty = true;
    _connection.start();
}

void AppLists::stopEditing()
{
    GetHAL().stopWebForm();
    _connection.stop();
    _received.reset();
    _address.clear();
    show(Page::Home, PhoneRow);
}

void AppLists::updateEditing(std::uint32_t now, input::KeyEvent event)
{
    using State = common::Connection::State;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        stopEditing();
        return;
    }
    const State before = _connection.state();
    const State state  = _connection.update();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    if (state != before) {
        _dirty = true;
        if (state == State::Failed) {
            GetHAL().stopWebForm();
            _address.clear();
        }
    }
    if (event == input::KeyEvent::OkPressed && stopped) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startEditing();
        return;
    }
    if (state == State::Connected && _address.empty()) {
        // The address arrives shortly after the connection.
        auto received = std::make_shared<Received>();
        _address = GetHAL().startWebSite(lists::MaximumFormSize, [received, copy = _lists](const WebRequest& request) {
            WebReply reply;
            if (!request.post) {
                reply.body = lists::formPage(copy);
                return reply;
            }
            lists::Lists changed = copy;
            const bool success   = lists::applyForm(request.body, changed);
            if (success) {
                std::lock_guard<std::mutex> lock(received->mutex);
                received->lists = std::move(changed);
                received->ready = true;
            }
            reply.body = lists::answerPage(success);
            return reply;
        });
        if (!_address.empty()) {
            _received = std::move(received);
            _dirty    = true;
        }
    }
    if (_received != nullptr) {
        std::unique_lock<std::mutex> lock(_received->mutex);
        if (_received->ready) {
            _lists = std::move(_received->lists);
            lock.unlock();
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            stopEditing();
            notify("Saved", false);
            save();
            return;
        }
    }
    if (::view::getToastManager().update(now) || std::exchange(_dirty, false)) {
        ::view::drawQrPage(Theme, _address, _address.empty() ? _connection.message() : "Scan to write",
                           _address.empty() ? (stopped ? "OK to retry" : "") : "Same Wi-Fi as this device");
        ::view::getToastManager().draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}
