/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_quick_keys.h"

#include "key_store.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>

using namespace quick_keys;
using motion_game::write;

namespace {

constexpr ::view::ListTheme Theme = {
    .background = 0xF3E2F6,
    .surface    = 0xFDF9FE,
    .text       = 0x5F3A6B,
    .secondary  = 0x8F6B9A,
    .accent     = 0xB982CB,
    .track      = 0xDFC3E6,
};
constexpr std::uint32_t White = 0xFFFFFF;

constexpr std::uint32_t OkHeldMs      = 600;
constexpr std::uint32_t RepeatAfterMs = 450;
constexpr std::uint32_t RepeatGapMs   = 60;
constexpr std::uint32_t LitMs         = 260;
constexpr std::uint32_t NewsMs        = 1500;

constexpr int CardX           = 12;
constexpr int CardWidth       = 216;
constexpr int CardHeight      = 56;
constexpr int FirstCard       = 34;
constexpr int CardStep        = 61;
constexpr const char* Names[] = {"PREV", "OK", "NEXT"};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

}  // namespace

AppQuickKeys::AppQuickKeys() : _theme_color(Theme.background)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Quick Keys";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_quick_keys);
    app_info.userData = &_theme_color;
}

void AppQuickKeys::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppQuickKeys::onOpen()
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
    _key_manager = {};
    _list        = std::make_unique<::view::ListView>(Theme);
    _keys        = load();
    _ready       = false;
    _lit         = false;
    _news.clear();
    show(Page::Keys);

    struct Loaded {
        remotes::Book book;
        remotes::Remote copied;
    };
    auto loaded = std::make_shared<Loaded>();
    _worker.post(
        [loaded]() {
            loaded->copied.name = "IR Copy";
            for (std::size_t slot = 0; slot < remotes::CopySlotCount; ++slot) {
                IrRawSignal signal;
                if (GetHAL().loadIrRawSignal(slot, signal)) {
                    loaded->copied.buttons.push_back({"Signal " + std::to_string(slot + 1), slot});
                }
            }
            return remotes::loadBook(loaded->book) != remotes::LoadResult::Damaged;
        },
        [this, loaded](bool) {
            _book = std::move(loaded->book);
            _groups.clear();
            for (const auto& remote : _book.remotes) {
                if (!remote.buttons.empty()) {
                    _groups.push_back(remote);
                }
            }
            if (!loaded->copied.buttons.empty()) {
                _groups.push_back(std::move(loaded->copied));
            }
            _ready = true;
            _dirty = true;
        });
}

void AppQuickKeys::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    _worker.poll();
    updatePlayer(now);
    if (_page == Page::Keys) {
        updateKeys(now, event);
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page == Page::Item) {
            show(Page::Group, _group);
        } else if (_page == Page::Group) {
            show(Page::Edit, _edited);
        } else {
            show(_page == Page::Edit ? Page::Sets : Page::Keys, _keys.current);
        }
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        choose(_list->selected());
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

void AppQuickKeys::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _worker.detach();
    _player.stop();
    _list.reset();
    _book = {};
    _groups.clear();
    GetHAL().endIrRaw();
    GetHAL().setIrPowerEnabled(false);
}

/* ---------------------------------- Lists --------------------------------- */

AppQuickKeys::Label AppQuickKeys::labelOf(const Key& key) const
{
    if (key.kind == Key::Kind::Macro) {
        return {key.macro, "Macro"};
    }
    if (key.kind == Key::Kind::Signal) {
        for (const auto& group : _groups) {
            for (const auto& button : group.buttons) {
                if (button.slot == key.slot) {
                    return {button.name, group.name};
                }
            }
        }
        return {_ready ? "Deleted" : "...", ""};
    }
    return {"Empty", ""};
}

std::string AppQuickKeys::setName(const KeySet& set) const
{
    // The first remote among its keys, or the first macro.
    for (const auto& key : set) {
        if (const auto label = labelOf(key); key.kind == Key::Kind::Signal && !label.second.empty()) {
            return label.second;
        }
    }
    for (const auto& key : set) {
        if (key.kind == Key::Kind::Macro) {
            return key.macro;
        }
    }
    return "Quick Keys";
}

void AppQuickKeys::show(Page page, std::size_t selected)
{
    _page  = page;
    _dirty = true;
    _held.reset();
    _ok_since.reset();
    if (page != Page::Keys) {
        fillList(selected);
    }
}

void AppQuickKeys::fillList(std::size_t selected)
{
    std::vector<::view::ListRow> rows;
    _header = "Quick Keys";
    switch (_page) {
        case Page::Sets:
            for (const auto& set : _keys.sets) {
                std::string text;
                for (const auto& key : set) {
                    text += (text.empty() ? "" : ", ") + (key.kind == Key::Kind::None ? "-" : labelOf(key).first);
                }
                rows.push_back({setName(set), std::move(text), -1});
            }
            rows.push_back({"Change the keys", "Of " + setName(currentSet()), -1});
            if (_keys.sets.size() < MaximumSets) {
                rows.push_back({"New set", "Three more keys", -1});
            }
            break;
        case Page::Edit:
            _header = setName(currentSet());
            for (std::size_t index = 0; index < KeyCount; ++index) {
                const auto label = labelOf(currentSet()[index]);
                rows.push_back({std::string(Names[index]) + ": " + label.first, label.second, -1});
            }
            rows.push_back({"Delete this set", "", -1});
            break;
        case Page::Group:
            _header = std::string(Names[_edited]) + " sends";
            for (const auto& group : _groups) {
                rows.push_back({group.name, std::to_string(group.buttons.size()) + " signals", -1});
            }
            for (const auto& macro : _book.macros) {
                if (!macro.steps.empty()) {
                    rows.push_back({macro.name, "Macro", -1});
                }
            }
            rows.push_back({"Nothing", rows.empty() ? "Add signals in Remotes" : "", -1});
            break;
        default:
            _header = _groups[_group].name;
            for (const auto& button : _groups[_group].buttons) {
                rows.push_back({button.name, "", -1});
            }
            break;
    }
    selected = std::min(selected, rows.size() - 1);
    _list->setHeader(_header, false);
    _list->setRows(std::move(rows));
    _list->select(selected);
    _list->redraw();
}

void AppQuickKeys::choose(std::size_t selected)
{
    switch (_page) {
        case Page::Sets:
            if (selected < _keys.sets.size()) {
                _keys.current = selected;
                save();
                show(Page::Keys);
            } else if (selected == _keys.sets.size()) {
                show(Page::Edit);
            } else {
                _keys.sets.emplace_back();
                _keys.current = _keys.sets.size() - 1;
                save();
                show(Page::Edit);
            }
            break;
        case Page::Edit:
            if (selected < KeyCount) {
                _edited = selected;
                show(Page::Group);
            } else {
                removeSet(_keys, _keys.current);
                save();
                show(Page::Sets, _keys.current);
            }
            break;
        case Page::Group: {
            if (selected < _groups.size()) {
                _group = selected;
                show(Page::Item);
                break;
            }
            std::size_t place = selected - _groups.size();
            for (const auto& macro : _book.macros) {
                if (!macro.steps.empty() && place-- == 0) {
                    setKey({Key::Kind::Macro, 0, macro.name});
                    return;
                }
            }
            setKey({});
            break;
        }
        default:
            setKey({Key::Kind::Signal, _groups[_group].buttons[selected].slot, {}});
            break;
    }
}

void AppQuickKeys::setKey(Key key)
{
    _keys.sets[_keys.current][_edited] = std::move(key);
    save();
    // On to the next one, because a set usually is filled at once.
    show(Page::Edit, std::min(_edited + 1, KeyCount - 1));
}

void AppQuickKeys::save()
{
    if (!quick_keys::save(_keys)) {
        mclog::tagWarn(getAppInfo().name, "failed to save");
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
}

/* ---------------------------------- Keys ---------------------------------- */

void AppQuickKeys::updateKeys(std::uint32_t now, input::KeyEvent event)
{
    switch (event) {
        case input::KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            close();
            return;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next: {
            // Signals leave when the button goes down, like on a real remote.
            const std::size_t index = event == input::KeyEvent::Previous ? 0 : 2;
            send(index, false);
            _held       = index;
            _held_since = now;
            break;
        }
        case input::KeyEvent::OkPressed:
            _ok_since = now;
            break;
        case input::KeyEvent::OkReleased:
            if (_ok_since) {
                _ok_since.reset();
                send(1, false);
            }
            break;
        default:
            break;
    }
    if (_ok_since && now - *_ok_since >= OkHeldMs) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _player.stop();
        show(Page::Sets, _keys.current);
        return;
    }
    updateRepeat(now);
    if (_lit && now - _lit_at >= LitMs && !_player.playing()) {
        _lit   = false;
        _dirty = true;
    }
    if (!_news.empty() && now - _lit_at >= NewsMs && !_player.playing()) {
        _news.clear();
        _dirty = true;
    }
    if (_dirty) {
        _dirty = false;
        drawKeys();
        GetHAL().presentGfx();
    }
}

void AppQuickKeys::updateRepeat(std::uint32_t now)
{
    if (!_held) {
        return;
    }
    const bool down = *_held == 0 ? GetHAL().btnB.isPressed() : GetHAL().btnC.isPressed();
    if (!down || currentSet()[*_held].kind != Key::Kind::Signal) {
        _held.reset();
    } else if (!_player.playing() && !_worker.busy() && now - _held_since >= RepeatAfterMs) {
        send(*_held, true);
    }
}

void AppQuickKeys::send(std::size_t index, bool held)
{
    if (!_ready) {
        return;
    }
    const auto& key = currentSet()[index];
    std::vector<remotes::Step> steps;
    if (key.kind == Key::Kind::Signal) {
        steps.push_back({key.slot, held ? RepeatGapMs : 0});
    } else if (key.kind == Key::Kind::Macro) {
        const auto macro = std::find_if(_book.macros.begin(), _book.macros.end(),
                                        [&key](const auto& other) { return other.name == key.macro; });
        if (macro != _book.macros.end()) {
            steps = macro->steps;
        }
    }
    _active = index;
    _lit_at = GetHAL().millis();
    _dirty  = _dirty || !held;
    if (steps.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        _player.stop();
        _news = "Hold OK to choose";
        _lit  = false;
        return;
    }
    _lit = true;
    _news.clear();
    _player.start(std::move(steps), GetHAL().millis(), held);
}

void AppQuickKeys::updatePlayer(std::uint32_t now)
{
    const auto event = _player.update(now);
    if (event == remotes::MacroPlayer::Event::Step && _player.steps().size() > 1) {
        _news   = std::to_string(_player.index() + 1) + " of " + std::to_string(_player.steps().size());
        _lit_at = now;
        _dirty  = true;
    } else if (event == remotes::MacroPlayer::Event::Finished && !_news.empty()) {
        _news   = "Sent";
        _lit_at = now;
        _dirty  = true;
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    } else if (event == remotes::MacroPlayer::Event::Failed) {
        _news   = "Not sent";
        _lit    = false;
        _lit_at = now;
        _dirty  = true;
        _held.reset();
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
}

void AppQuickKeys::drawKeys() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(Theme.background);
    std::string title = setName(currentSet());
    if (_keys.sets.size() > 1) {
        title += ", " + std::to_string(_keys.current + 1) + " of " + std::to_string(_keys.sets.size());
    }
    write(canvas, title.c_str(), 120, 18, SmallFont, Theme.secondary, Theme.background);
    for (std::size_t index = 0; index < KeyCount; ++index) {
        const auto& key  = currentSet()[index];
        const auto label = labelOf(key);
        const int y      = FirstCard + CardStep * static_cast<int>(index);
        const int middle = y + CardHeight / 2;
        const bool lit   = _lit && _active == index;
        const bool empty = key.kind == Key::Kind::None;
        const auto card  = lit ? Theme.accent : Theme.surface;
        const auto disc  = lit ? White : (empty ? Theme.track : Theme.accent);
        const auto mark  = lit ? Theme.accent : White;
        gfx::fillSmoothRoundRect(canvas, CardX, y, CardWidth, CardHeight, 20, card);
        constexpr int DiscX = CardX + 30;
        gfx::fillSmoothCircle(canvas, DiscX, middle, 18, disc);
        if (index == 1) {
            gfx::fillSmoothCircle(canvas, DiscX, middle, 7, mark);
        } else {
            const int side = index == 0 ? -1 : 1;
            canvas.fillTriangle(DiscX + side * 9, middle, DiscX - side * 5, middle - 8, DiscX - side * 5, middle + 8,
                                mark);
        }
        const std::string& below = _active == index && !_news.empty() ? _news : label.second;
        const int text_x         = CardX + 58;
        const int text_width     = CardWidth - 72;
        write(canvas, ::view::fitText(canvas, &TitleFont, label.first, text_width).c_str(), text_x,
              below.empty() ? middle : y + 19, TitleFont, lit ? White : (empty ? Theme.secondary : Theme.text), card,
              lgfx::textdatum_t::middle_left);
        if (!below.empty()) {
            write(canvas, ::view::fitText(canvas, &SmallFont, below, text_width).c_str(), text_x, y + 40, SmallFont,
                  lit ? White : Theme.secondary, card, lgfx::textdatum_t::middle_left);
        }
    }
    write(canvas, "Hold OK to change", 120, 226, SmallFont, Theme.secondary, Theme.background);
}
