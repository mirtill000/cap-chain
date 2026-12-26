/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_remotes.h"

#include <algorithm>
#include <apps/app_settings/view/menu/action_item.h>
#include <apps/app_settings/view/menu/roller_item.h>
#include <apps/common/audio/audio.h>
#include <apps/common/qr_view/qr_view.h>
#include <apps/common/toast/toast.h>
#include <array>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using namespace remotes;

namespace {

constexpr std::uint32_t ListenTimeoutMs = 10000;
constexpr std::uint32_t CopiedShownMs   = 900;
constexpr std::uint32_t RepeatAfterMs   = 450;
constexpr std::uint32_t RepeatGapMs     = 60;

constexpr std::array<std::string_view, 10> RemoteNames = {
    "TV", "Soundbar", "Air con", "Set-top box", "Projector", "Hi-Fi", "Light", "Fan", "Heater", "Blinds",
};

constexpr std::array<std::string_view, 34> ButtonNames = {
    "Power", "On",    "Off",  "Vol +", "Vol -", "Mute", "Input", "CH +", "CH -", "OK",    "Up",     "Down",
    "Left",  "Right", "Back", "Home",  "Menu",  "Play", "Pause", "Stop", "Mode", "Speed", "Temp +", "Temp -",
    "1",     "2",     "3",    "4",     "5",     "6",    "7",     "8",    "9",    "0",
};

constexpr std::array<std::string_view, 5> MacroNames = {
    "Movie", "Music", "Good night", "All on", "All off",
};

constexpr std::array<std::uint32_t, 9> WaitTimes        = {0, 300, 500, 1000, 2000, 3000, 5000, 10000, 20000};
constexpr std::array<std::string_view, 9> WaitTimeNames = {
    "None", "0.3 s", "0.5 s", "1 s", "2 s", "3 s", "5 s", "10 s", "20 s",
};

template <std::size_t Size>
std::vector<std::string_view> listOf(const std::array<std::string_view, Size>& names)
{
    return {names.begin(), names.end()};
}

template <typename Items>
std::vector<std::string> namesOf(const Items& items)
{
    std::vector<std::string> names;
    for (const auto& item : items) {
        names.push_back(item.name);
    }
    return names;
}

}  // namespace

AppRemotes::AppRemotes()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Remotes";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_remotes);
    app_info.userData = &_theme_color;
}

void AppRemotes::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppRemotes::onOpen()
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

    hal.gfxCanvas().fillScreen(BackgroundColor);
    hal.presentGfx();
    _key_manager = {};
    _pages.clear();

    struct Loaded {
        Book book;
        Remote copied;
        LoadResult result = LoadResult::Empty;
    };
    auto loaded = std::make_shared<Loaded>();
    _worker.post(
        [loaded]() {
            loaded->result      = loadBook(loaded->book);
            loaded->copied.name = "IR Copy";
            for (std::size_t slot = 0; slot < CopySlotCount; ++slot) {
                IrRawSignal signal;
                if (GetHAL().loadIrRawSignal(slot, signal)) {
                    loaded->copied.buttons.push_back({"Signal " + std::to_string(slot + 1), slot});
                }
            }
            return true;
        },
        [this, loaded](bool) {
            _book   = std::move(loaded->book);
            _copied = std::move(loaded->copied);
            open({.page = Page::Home});
            if (loaded->result == LoadResult::Damaged) {
                notify("List damaged", true);
            }
        });
}

void AppRemotes::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    auto event              = _key_manager.update();

    _worker.poll();
    if (_pages.empty()) {
        return;
    }
    // File work lasts a few frames: only movement is accepted meanwhile.
    if (_worker.busy() && (event == input::KeyEvent::Home || event == input::KeyEvent::OkPressed)) {
        event = input::KeyEvent::None;
    }

    updatePlayback(now);
    switch (page().page) {
        case Page::Copy:
            updateCopy(now, event);
            break;
        case Page::Files:
            updateFiles(event);
            break;
        case Page::Run:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                _playback.reset();
                back();
            } else {
                _status_view->update(now);
            }
            break;
        case Page::TypeName:
            if (event == input::KeyEvent::Home) {
                audio::play_ui_sfx(audio::UiSfx::Back);
                back();
            } else if (_name_view->handleInput(event) == ::view::NameView::Result::Done) {
                const auto on_name     = page().onName;
                const std::string name = _name_view->name();
                on_name(name);
            } else {
                _name_view->update(now);
            }
            break;
        default:
            updateMenu(now, event);
            break;
    }
}

void AppRemotes::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _worker.detach();
    GetHAL().stopWebForm();
    _connection.stop();
    _site.reset();
    if (_listening) {
        GetHAL().cancelIrRawCapture();
        _listening = false;
    }
    _playback.reset();
    _held_slot.reset();
    _pending_action = nullptr;
    _menu.reset();
    _sections.clear();
    _texts.clear();
    _name_view.reset();
    _status_view.reset();
    _pages.clear();
    _book   = {};
    _copied = {};
    ::view::getToastManager().clear();

    GetHAL().endIrRaw();
    GetHAL().setIrPowerEnabled(false);
}

/* ---------------------------------- Pages --------------------------------- */

void AppRemotes::open(PageState state)
{
    if (!_pages.empty() && _menu != nullptr) {
        page().selected = _menu->getSelectedOptionIndex();
    }
    _pages.push_back(std::move(state));
    showPage();
}

void AppRemotes::back(std::size_t levels)
{
    if (levels >= _pages.size()) {
        close();
        return;
    }
    _pages.resize(_pages.size() - levels);
    showPage();
}

void AppRemotes::showPage()
{
    _held_slot.reset();
    _pending_action = nullptr;
    _menu.reset();
    _name_view.reset();
    _status_view.reset();
    switch (page().page) {
        case Page::TypeName:
            _name_view = std::make_unique<::view::NameView>(TypingTheme, "Name", MaximumNameSize, page().title);
            break;
        case Page::Copy:
        case Page::Run:
            _status_view = std::make_unique<StatusView>();
            _status_view->setContent(_status);
            break;
        case Page::Files:
            drawFiles();
            break;
        default:
            buildMenu();
            break;
    }
}

std::string_view AppRemotes::keep(std::string text)
{
    return _texts.emplace_back(std::move(text));
}

void AppRemotes::addSection(std::string title)
{
    _sections.emplace_back(keep(std::move(title)));
}

void AppRemotes::addAction(std::string label, Action action, bool enabled)
{
    // The action may replace the menu that is calling it: run it after the update.
    auto& item = _sections.back().addItem<settings::view::ActionItem>(
        keep(std::move(label)), [this, action = std::move(action)]() { _pending_action = action; });
    item.setEnabled(enabled);
    _item_slots.emplace_back();
}

void AppRemotes::addSignal(const remotes::Button& button)
{
    addAction(button.name, {});
    _item_slots.back() = button.slot;
}

void AppRemotes::buildMenu()
{
    _sections.clear();
    _texts.clear();
    _item_slots.clear();
    switch (page().page) {
        case Page::Home:
            buildHome();
            break;
        case Page::Remote:
            buildRemote();
            break;
        case Page::EditRemote:
            buildEditRemote();
            break;
        case Page::EditButton:
            buildEditButton();
            break;
        case Page::Macro:
            buildMacro();
            break;
        case Page::EditStep:
            buildEditStep();
            break;
        default:
            buildPickers();
            break;
    }

    _menu = std::make_unique<settings::view::MenuView>();
    _menu->setTheme(MenuTheme);
    _menu->init(std::move(_sections));
    _sections.clear();
    _menu->setOverlayDrawCallback(
        [](lgfx::LGFX_Sprite& canvas) { ::view::getToastManager().draw(canvas, BackgroundColor); });
    const int selected = std::clamp(page().selected, 0, static_cast<int>(_item_slots.size()) - 1);
    if (selected > 0) {
        _menu->moveTo(selected);
        const auto& frame = _menu->getSelectedKeyframe();
        _menu->getSelectorPostion().teleport(frame.x, frame.y);
        _menu->getSelectorShape().teleport(frame.width, frame.height);
    }
}

void AppRemotes::buildHome()
{
    addSection("Remotes");
    for (std::size_t index = 0; index < remoteCount(); ++index) {
        addAction(remoteAt(index).name, [this, index]() { open({.page = Page::Remote, .parent = index}); });
    }
    addAction(
        "New remote",
        [this]() {
            askName(listOf(RemoteNames), namesOf(_book.remotes), [this](std::string name) {
                _book.remotes.push_back({std::move(name), {}});
                saveBook();
                _pages.resize(1);
                page().selected = static_cast<int>(_book.remotes.size()) - 1;
                open({.page = Page::Remote, .parent = _book.remotes.size() - 1});
            });
        },
        _book.remotes.size() < MaximumRemotes);

    addSection("Macros");
    for (std::size_t index = 0; index < _book.macros.size(); ++index) {
        addAction(_book.macros[index].name, [this, index]() { open({.page = Page::Macro, .parent = index}); });
    }
    addAction(
        "New macro",
        [this]() {
            askName(listOf(MacroNames), namesOf(_book.macros), [this](std::string name) {
                _book.macros.push_back({std::move(name), {}});
                saveBook();
                _pages.resize(1);
                page().selected = static_cast<int>(remoteCount() + _book.macros.size());
                // "Run" needs a step first.
                open({.page = Page::Macro, .parent = _book.macros.size() - 1, .selected = 1});
            });
        },
        hasSignals() && _book.macros.size() < MaximumMacros);

    addSection("Files");
    addAction("Send and receive", [this]() { openFiles(); });
}

void AppRemotes::buildRemote()
{
    const std::size_t index = page().parent;
    const Remote& remote    = remoteAt(index);
    addSection(remote.name);
    for (const auto& button : remote.buttons) {
        addSignal(button);
    }
    if (index >= _book.remotes.size()) {
        return;
    }
    addAction(
        "Add button",
        [this, index]() {
            askName(listOf(ButtonNames), namesOf(_book.remotes[index].buttons), [this, index](std::string name) {
                back(page().page == Page::TypeName && _pages[_pages.size() - 2].page == Page::PickName ? 2 : 1);
                copySignal(index, std::nullopt, std::move(name));
            });
        },
        remote.buttons.size() < MaximumButtons && findFreeSlot(_book).has_value());
    addAction("Edit", [this, index]() { open({.page = Page::EditRemote, .parent = index}); });
}

void AppRemotes::buildEditRemote()
{
    const std::size_t index = page().parent;
    const Remote& remote    = _book.remotes[index];
    addSection(remote.name);
    addAction("Rename", [this, index]() {
        typeName(_book.remotes[index].name, [this, index](std::string name) {
            _book.remotes[index].name = std::move(name);
            saveBook();
            back();
        });
    });
    addAction("Delete", [this, index]() {
        confirm("Delete " + _book.remotes[index].name + "?", [this, index]() { deleteRemote(index); });
    });
    if (remote.buttons.empty()) {
        return;
    }
    addSection("Buttons");
    for (std::size_t button = 0; button < remote.buttons.size(); ++button) {
        addAction(remote.buttons[button].name,
                  [this, index, button]() { open({.page = Page::EditButton, .parent = index, .child = button}); });
    }
}

void AppRemotes::buildEditButton()
{
    const std::size_t index  = page().parent;
    const std::size_t button = page().child;
    addSection(_book.remotes[index].buttons[button].name);
    addAction("Copy again",
              [this, index, button]() { copySignal(index, button, _book.remotes[index].buttons[button].name); });
    addAction("Rename", [this, index, button]() {
        typeName(_book.remotes[index].buttons[button].name, [this, index, button](std::string name) {
            _book.remotes[index].buttons[button].name = std::move(name);
            saveBook();
            back();
        });
    });
    addAction("Delete", [this, index, button]() {
        confirm("Delete " + _book.remotes[index].buttons[button].name + "?",
                [this, index, button]() { deleteButton(index, button); });
    });
}

void AppRemotes::buildMacro()
{
    const std::size_t index = page().parent;
    const Macro& macro      = _book.macros[index];
    addSection(macro.name);
    addAction(
        "Run", [this, index]() { play(_book.macros[index].steps, _book.macros[index].name, true); },
        !macro.steps.empty());

    addSection("Steps");
    for (std::size_t step = 0; step < macro.steps.size(); ++step) {
        addAction(signalName(macro.steps[step].slot),
                  [this, index, step]() { open({.page = Page::EditStep, .parent = index, .child = step}); });
    }
    addAction(
        "Add step", [this, index]() { open({.page = Page::PickRemote, .parent = index}); },
        hasSignals() && macro.steps.size() < MaximumSteps);

    addSection("Macro");
    addAction("Rename", [this, index]() {
        typeName(_book.macros[index].name, [this, index](std::string name) {
            _book.macros[index].name = std::move(name);
            saveBook();
            back();
        });
    });
    addAction("Delete", [this, index]() {
        confirm("Delete " + _book.macros[index].name + "?", [this, index]() {
            _book.macros.erase(_book.macros.begin() + static_cast<std::ptrdiff_t>(index));
            saveBook();
            back(_pages.size() - 1);
        });
    });
}

void AppRemotes::buildEditStep()
{
    const std::size_t index = page().parent;
    const std::size_t step  = page().child;
    const Step& current     = _book.macros[index].steps[step];
    addSection(signalName(current.slot));

    const auto wait = std::lower_bound(WaitTimes.begin(), WaitTimes.end() - 1, current.waitMs);
    _sections.back().addItem<settings::view::RollerItem>(
        "Then wait", listOf(WaitTimeNames), static_cast<int>(wait - WaitTimes.begin()), false,
        settings::view::RollerItem::ChangedCallback{}, [this, index, step](int selected) {
            _book.macros[index].steps[step].waitMs = WaitTimes[static_cast<std::size_t>(selected)];
            saveBook();
            return true;
        });
    _item_slots.emplace_back();

    addAction(
        "Move up",
        [this, index, step]() {
            auto& steps = _book.macros[index].steps;
            std::swap(steps[step], steps[step - 1]);
            saveBook();
            _pages[_pages.size() - 2].selected = static_cast<int>(step);
            back();
        },
        step > 0);
    addAction("Remove", [this, index, step]() {
        auto& steps = _book.macros[index].steps;
        steps.erase(steps.begin() + static_cast<std::ptrdiff_t>(step));
        saveBook();
        back();
    });
}

void AppRemotes::buildPickers()
{
    const std::size_t index = page().parent;
    if (page().page == Page::PickRemote) {
        addSection("Remote");
        for (std::size_t remote = 0; remote < remoteCount(); ++remote) {
            if (!remoteAt(remote).buttons.empty()) {
                addAction(remoteAt(remote).name, [this, index, remote]() {
                    open({.page = Page::PickButton, .parent = index, .child = remote});
                });
            }
        }
    } else if (page().page == Page::PickButton) {
        const Remote& remote = remoteAt(page().child);
        addSection(remote.name);
        for (const auto& button : remote.buttons) {
            addAction(button.name, [this, index, slot = button.slot]() {
                auto& steps = _book.macros[index].steps;
                steps.push_back({slot, DefaultWaitMs});
                saveBook();
                // Stay on "Add step": macros usually have several.
                _pages[_pages.size() - 3].selected = static_cast<int>(steps.size()) + 1;
                back(2);
            });
        }
    } else if (page().page == Page::PickName) {
        addSection("Name");
        for (const auto name : page().names) {
            if (std::find(page().used.begin(), page().used.end(), name) == page().used.end()) {
                addAction(std::string(name), [this, name]() {
                    const auto on_name = page().onName;
                    on_name(std::string(name));
                });
            }
        }
        addAction("Other...", [this]() { typeName({}, page().onName); });
    } else {
        addSection(page().title);
        addAction("No", [this]() { back(); });
        addAction("Yes", [this]() {
            const auto on_confirm = page().onConfirm;
            on_confirm();
        });
    }
}

/* ---------------------------------- Input --------------------------------- */

void AppRemotes::updateMenu(std::uint32_t now, input::KeyEvent event)
{
    const int selected = _menu->getSelectedOptionIndex();
    const auto slot    = _item_slots[static_cast<std::size_t>(selected)];
    if (event == input::KeyEvent::OkPressed && slot.has_value() && !_playback.has_value()) {
        // Signals leave when the button goes down, like on a real remote.
        play({{*slot, 0}}, {}, false);
        _held_slot  = slot;
        _held_since = now;
    }
    if (!_menu->handleInput(event) && event == input::KeyEvent::Home) {
        back();
        return;
    }
    updateRepeat(now);

    if (::view::getToastManager().update(now)) {
        _menu->redraw();
    }
    _menu->update(now);
    if (_pending_action) {
        const auto action = std::exchange(_pending_action, nullptr);
        action();
    }
}

void AppRemotes::updateRepeat(std::uint32_t now)
{
    if (!_held_slot.has_value()) {
        return;
    }
    if (!GetHAL().btnA.isPressed()) {
        _held_slot.reset();
    } else if (!_playback.has_value() && !_worker.busy() && now - _held_since >= RepeatAfterMs) {
        play({{*_held_slot, RepeatGapMs}}, {}, false);
    }
}

/* --------------------------------- Actions -------------------------------- */

void AppRemotes::askName(std::vector<std::string_view> names, std::vector<std::string> used, NameAction onName)
{
    PageState state;
    state.page   = Page::PickName;
    state.names  = std::move(names);
    state.used   = std::move(used);
    state.onName = std::move(onName);
    open(std::move(state));
}

void AppRemotes::typeName(std::string current, NameAction onName)
{
    PageState state;
    state.page   = Page::TypeName;
    state.title  = std::move(current);
    state.onName = std::move(onName);
    open(std::move(state));
}

void AppRemotes::confirm(std::string title, Action onConfirm)
{
    PageState state;
    state.page      = Page::Confirm;
    state.title     = std::move(title);
    state.onConfirm = std::move(onConfirm);
    open(std::move(state));
}

void AppRemotes::copySignal(std::size_t remote, std::optional<std::size_t> button, std::string name)
{
    _playback.reset();
    _copy_name   = std::move(name);
    _copy_button = button;
    startListening();
    open({.page = Page::Copy, .parent = remote});
}

void AppRemotes::startListening()
{
    _copy_closes = 0;
    _listening   = GetHAL().startIrRawCapture(ListenTimeoutMs);
    if (_listening) {
        _status = {StatusContent::Kind::Listening, "Press " + _copy_name, "Point the remote here"};
    } else {
        _status = {StatusContent::Kind::Failure, "Copy failed", "OK to try again"};
    }
    if (_status_view != nullptr) {
        _status_view->setContent(_status);
    }
}

void AppRemotes::updateCopy(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (std::exchange(_listening, false)) {
            GetHAL().cancelIrRawCapture();
        }
        back();
        return;
    }
    if (_copy_closes != 0) {
        if (static_cast<std::int32_t>(now - _copy_closes) >= 0) {
            back();
            return;
        }
    } else if (_listening) {
        IrRawSignal signal;
        const auto result = GetHAL().pollIrRawCapture(signal);
        if (result == IrRawCaptureResult::Success) {
            _listening = false;
            storeCopiedSignal(std::move(signal));
        } else if (result != IrRawCaptureResult::Pending) {
            _listening = false;
            audio::play_ui_sfx(audio::UiSfx::Boundary);
            _status = {StatusContent::Kind::Failure,
                       result == IrRawCaptureResult::Timeout ? "Nothing received" : "Copy failed", "OK to try again"};
            _status_view->setContent(_status);
        }
    } else if (event == input::KeyEvent::OkPressed && _status.kind == StatusContent::Kind::Failure) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startListening();
    }
    _status_view->update(GetHAL().millis());
}

void AppRemotes::storeCopiedSignal(IrRawSignal signal)
{
    const std::size_t remote = page().parent;
    const auto slot =
        _copy_button.has_value() ? _book.remotes[remote].buttons[*_copy_button].slot : findFreeSlot(_book).value_or(0);
    _worker.post(
        [slot, signal = std::move(signal)]() { return slot >= FirstSlot && GetHAL().saveIrRawSignal(slot, signal); },
        [this, remote, slot](bool saved) {
            if (saved) {
                if (!_copy_button.has_value()) {
                    auto& buttons = _book.remotes[remote].buttons;
                    buttons.push_back({_copy_name, slot});
                    saveBook();
                    _pages[_pages.size() - 2].selected = static_cast<int>(buttons.size()) - 1;
                }
                audio::play_ui_sfx(audio::UiSfx::Confirm);
                _status      = {StatusContent::Kind::Success, "Copied", _copy_name};
                _copy_closes = GetHAL().millis() + CopiedShownMs;
            } else {
                audio::play_ui_sfx(audio::UiSfx::Boundary);
                _status = {StatusContent::Kind::Failure, "Not saved", "OK to try again"};
            }
            _status_view->setContent(_status);
        });
}

void AppRemotes::deleteButton(std::size_t remote, std::size_t button)
{
    auto& buttons          = _book.remotes[remote].buttons;
    const std::size_t slot = buttons[button].slot;
    buttons.erase(buttons.begin() + static_cast<std::ptrdiff_t>(button));
    removeSteps(_book, slot);
    saveBook();
    _worker.post([slot]() { return GetHAL().removeIrRawSignal(slot); });
    back(2);
}

void AppRemotes::deleteRemote(std::size_t remote)
{
    std::vector<std::size_t> slots;
    for (const auto& button : _book.remotes[remote].buttons) {
        slots.push_back(button.slot);
        removeSteps(_book, button.slot);
    }
    _book.remotes.erase(_book.remotes.begin() + static_cast<std::ptrdiff_t>(remote));
    saveBook();
    _worker.post([slots]() {
        for (const auto slot : slots) {
            GetHAL().removeIrRawSignal(slot);
        }
        return true;
    });
    back(_pages.size() - 1);
}

void AppRemotes::saveBook()
{
    _worker.post([book = _book]() { return remotes::saveBook(book); },
                 [this](bool saved) {
                     if (!saved) {
                         notify("Not saved", true);
                     }
                 });
}

void AppRemotes::notify(std::string_view message, bool error)
{
    ::view::pop_a_toast(message, error ? ::view::ToastType::Error : ::view::ToastType::Info);
}

/* ---------------------------------- Files --------------------------------- */

void AppRemotes::openFiles()
{
    _playback.reset();
    _site_address.clear();
    _site_news.clear();
    _connection.start();
    open({.page = Page::Files});
}

void AppRemotes::updateFiles(input::KeyEvent event)
{
    using State        = common::Connection::State;
    const State before = _connection.state();
    const State state  = _connection.update();
    bool changed       = state != before;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        // A file being added is finished first.
        GetHAL().stopWebForm();
        _connection.stop();
        if (_site != nullptr) {
            _site->takeChanges(_book);
            _site.reset();
        }
        if (!_site_news.empty()) {
            _pages.front().selected = static_cast<int>(_book.remotes.size()) - 1;
        }
        back();
        return;
    }
    if (event == input::KeyEvent::OkPressed && (state == State::Failed || state == State::NotSetUp)) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _connection.start();
        changed = true;
    }
    if (changed && state == State::Failed) {
        GetHAL().stopWebForm();
        _site_address.clear();
    }
    if (state == State::Connected && _site_address.empty()) {
        // The address arrives shortly after the connection.
        if (_site == nullptr) {
            _site = std::make_shared<FileSite>(_book);
        }
        _site_address = GetHAL().startWebSite(
            MaximumUpload, [site = _site](const WebRequest& request) { return site->answer(request); });
        changed = changed || !_site_address.empty();
    }
    if (_site != nullptr && _site->takeChanges(_book)) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _site_news = "Added " + _book.remotes.back().name;
        changed    = true;
    }
    if (changed) {
        drawFiles();
    }
}

void AppRemotes::drawFiles() const
{
    using State        = common::Connection::State;
    const State state  = _connection.state();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    if (_site_address.empty()) {
        ::view::drawQrPage(TypingTheme, {}, _connection.message(), stopped ? "OK to retry" : "");
    } else {
        ::view::drawQrPage(TypingTheme, _site_address, _site_news.empty() ? "Scan to open" : _site_news,
                           "Same Wi-Fi as this device");
    }
    GetHAL().presentGfx();
}

/* -------------------------------- Playback -------------------------------- */

void AppRemotes::play(std::vector<Step> steps, std::string title, bool visible)
{
    _playback          = Playback{};
    _playback->steps   = std::move(steps);
    _playback->title   = std::move(title);
    _playback->visible = visible;
    _playback->next    = GetHAL().millis();
    if (visible) {
        _status = {StatusContent::Kind::Running, _playback->title, {}, 0, static_cast<int>(_playback->steps.size())};
        open({.page = Page::Run});
    }
}

void AppRemotes::updatePlayback(std::uint32_t now)
{
    if (!_playback.has_value() || _playback->loading || static_cast<std::int32_t>(now - _playback->next) < 0) {
        return;
    }
    if (_playback->index >= _playback->steps.size()) {
        const bool visible = _playback->visible;
        _playback.reset();
        if (visible) {
            back();
        }
        return;
    }

    const Step step = _playback->steps[_playback->index];
    if (_playback->visible) {
        _status.step    = static_cast<int>(_playback->index) + 1;
        _status.caption = signalName(step.slot);
        _status_view->setContent(_status);
    }
    _playback->loading = true;
    // One signal at a time: a long macro would not fit in the internal memory.
    auto signal = std::make_shared<IrRawSignal>();
    _worker.post(
        [signal, slot = step.slot]() {
            if (!GetHAL().loadIrRawSignal(slot, *signal)) {
                return false;
            }
            *signal = withRequiredRepeats(std::move(*signal));
            return true;
        },
        [this, signal, wait = step.waitMs](bool loaded) {
            if (!_playback.has_value()) {
                return;
            }
            if (!loaded || !GetHAL().sendIrRaw(*signal)) {
                const bool visible = _playback->visible;
                _playback.reset();
                _held_slot.reset();
                audio::play_ui_sfx(audio::UiSfx::Boundary);
                notify("Not sent", true);
                if (visible) {
                    back();
                }
                return;
            }
            _playback->loading = false;
            _playback->next    = GetHAL().millis() + wait;
            ++_playback->index;
        });
}

/* ---------------------------------- Data ---------------------------------- */

const Remote& AppRemotes::remoteAt(std::size_t index) const
{
    return index < _book.remotes.size() ? _book.remotes[index] : _copied;
}

std::size_t AppRemotes::remoteCount() const
{
    return _book.remotes.size() + (_copied.buttons.empty() ? 0 : 1);
}

bool AppRemotes::hasSignals() const
{
    for (std::size_t index = 0; index < remoteCount(); ++index) {
        if (!remoteAt(index).buttons.empty()) {
            return true;
        }
    }
    return false;
}

std::string AppRemotes::signalName(std::size_t slot) const
{
    for (std::size_t index = 0; index < remoteCount(); ++index) {
        for (const auto& button : remoteAt(index).buttons) {
            if (button.slot == slot) {
                return remoteAt(index).name + " " + button.name;
            }
        }
    }
    return "Missing signal";
}
