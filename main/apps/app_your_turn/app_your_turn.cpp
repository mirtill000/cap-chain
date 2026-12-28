/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_your_turn.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/game/game.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using namespace your_turn;

namespace {

constexpr char SavedKey[]            = "your_turn";
constexpr float Pi                   = 3.14159265F;
constexpr std::uint32_t FlipMs       = 1300;
constexpr float FlipHeight           = 26.0F;
constexpr std::uint32_t PlayerMs     = 140;
constexpr std::uint32_t ClockFrameMs = 100;
constexpr std::uint32_t LastSeconds  = 5;
constexpr std::uint32_t AlarmEveryMs = 3000;
constexpr int MaximumAlarms          = 5;
// Then the display can turn off: somebody forgot it.
constexpr std::uint32_t LongestTurnMs = 10 * 60 * 1000;

void playTimeUp()
{
    for (int beep = 0; beep < 3; ++beep) {
        audio::play_effect(
            {audio::EffectShape::Triangle, 988.0F, 988.0F, 0.12F, 0.5F, 0.18F * static_cast<float>(beep)});
    }
}

std::string playersText(int players)
{
    return std::to_string(players) + " players";
}

int changeOf(input::KeyEvent event)
{
    return event == input::KeyEvent::Next ? 1 : (event == input::KeyEvent::Previous ? -1 : 0);
}

}  // namespace

AppYourTurn::AppYourTurn()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Your Turn";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_your_turn);
    app_info.userData = &_theme_color;
}

void AppYourTurn::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppYourTurn::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _options     = parse(GetHAL().loadAppText(SavedKey));
    _saved       = _options;
    _list        = std::make_unique<::view::ListView>(Theme);
    show(Page::Menu);
}

void AppYourTurn::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page == Page::Menu) {
            close();
        } else {
            show(_page == Page::Teams ? Page::TeamSetup : (_page == Page::Clock ? Page::ClockSetup : Page::Menu));
        }
        return;
    }
    bool drawn = false;
    switch (_page) {
        case Page::Menu:
            updateMenu(now, event);
            break;
        case Page::Coin:
            drawn = updateCoin(now, event);
            break;
        case Page::Draw:
            drawn = updateDraw(now, event);
            break;
        case Page::TeamSetup:
        case Page::ClockSetup:
            drawn = updateSetup(now, event);
            break;
        case Page::Teams:
            drawn = updateTeams(now, event);
            break;
        case Page::Clock:
            drawn = updateClock(now, event);
            break;
    }
    if (drawn) {
        GetHAL().presentGfx();
    }
}

void AppYourTurn::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    saveOptions();
    _list.reset();
    _coin.reset();
    _teams.clear();
}

void AppYourTurn::saveOptions()
{
    if (_options == _saved) {
        return;
    }
    _saved = _options;
    if (!GetHAL().saveAppText(SavedKey, serialize(_options))) {
        mclog::tagWarn(getAppInfo().name, "failed to save");
    }
}

void AppYourTurn::show(Page page)
{
    const std::uint32_t now = GetHAL().millis();
    _page                   = page;
    _dirty                  = true;
    _moving                 = false;
    _coin.reset();
    _shake.wait(now);
    switch (page) {
        case Page::Menu:
            saveOptions();
            _list->setHeader("Your Turn", false);
            _list->setRows(
                {{"Flip a coin", "Heads or tails", -1},
                 {"Pick a player", playersText(_options.players), -1},
                 {"Make teams", playersText(_options.players) + ", " + std::to_string(_options.teams) + " teams", -1},
                 {"Turn clock",
                  playersText(_options.players) + ", " + limitName(Limits[static_cast<std::size_t>(_options.limit)]),
                  -1}});
            _list->redraw();
            break;
        case Page::Coin:
            _coin        = std::make_unique<Coin>();
            _tails       = false;
            _heads_count = 0;
            _tails_count = 0;
            break;
        case Page::Draw:
            _draw.reset();
            _drawn = false;
            _lit   = -1;
            break;
        case Page::TeamSetup:
        case Page::ClockSetup:
            _field = 0;
            break;
        case Page::Teams:
            _teams  = makeTeams(_options.players, _options.teams, game::random);
            _shown  = 0;
            _from   = now;
            _moving = true;
            break;
        case Page::Clock:
            _clock.start(_options.players, Limits[static_cast<std::size_t>(_options.limit)]);
            _tick_at      = now;
            _shown_second = 0;
            _alarms       = 0;
            break;
    }
}

void AppYourTurn::updateMenu(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::OkPressed) {
        constexpr Page Pages[] = {Page::Coin, Page::Draw, Page::TeamSetup, Page::ClockSetup};
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        show(Pages[std::min<std::size_t>(_list->selected(), 3)]);
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

/* ---------------------------------- Coin ---------------------------------- */

bool AppYourTurn::updateCoin(std::uint32_t now, input::KeyEvent event)
{
    const bool shaken = _shake.update(now);
    if (!_moving && (shaken || event == input::KeyEvent::OkPressed)) {
        _moving = true;
        _from   = now;
        // The turns start from the side that is up.
        _tails = game::random(2) == 1;
        audio::play_effect({audio::EffectShape::Triangle, 700.0F, 1500.0F, 0.18F, 0.3F});
    }
    if (_moving) {
        screen_off::stayOn();
        _shake.wait(now);
        const float time = static_cast<float>(now - _from) / static_cast<float>(FlipMs);
        if (time < 1.0F) {
            _coin->draw((_tails ? 7.0F : 8.0F) * (1.0F - (1.0F - time) * (1.0F - time)),
                        std::sin(time * Pi) * FlipHeight, "", "");
            return true;
        }
        _moving = false;
        _dirty  = true;
        ++(_tails ? _tails_count : _heads_count);
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    }
    if (!_dirty) {
        return false;
    }
    _dirty           = false;
    const bool first = _heads_count + _tails_count == 0;
    _coin->draw(_tails ? 1.0F : 0.0F, 0.0F, first ? "Ready?" : (_tails ? "Tails" : "Heads"),
                first ? "OK or a shake to flip"
                      : "Heads " + std::to_string(_heads_count) + ", tails " + std::to_string(_tails_count));
    return true;
}

/* ---------------------------------- Draw ---------------------------------- */

bool AppYourTurn::updateDraw(std::uint32_t now, input::KeyEvent event)
{
    const bool shaken = _shake.update(now);
    if (!_moving && (shaken || event == input::KeyEvent::OkPressed)) {
        _moving = true;
        _drawn  = true;
        _dirty  = true;
        _draw.start(_options.players, now, game::random);
    } else if (const int change = changeOf(event); change != 0 && !_moving) {
        const int before = _options.players;
        changePlayers(_options, change);
        audio::play_ui_sfx(_options.players != before ? audio::UiSfx::Navigate : audio::UiSfx::Boundary);
        _draw.reset();
        _drawn = false;
        _dirty = true;
    }
    if (_moving) {
        screen_off::stayOn();
        _shake.wait(now);
        if (!_draw.running(now)) {
            _moving = false;
            _dirty  = true;
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        }
    }
    const int lit = _drawn ? _draw.player(now) : -1;
    if (_moving && lit != _lit) {
        audio::play_note(static_cast<std::uint8_t>(72 + lit), 0.02F, 0.3F);
    }
    if (!_dirty && lit == _lit) {
        return false;
    }
    _dirty = false;
    _lit   = lit;
    drawPlayers(_options.players, lit, !_moving);
    return true;
}

/* ---------------------------------- Teams --------------------------------- */

bool AppYourTurn::updateSetup(std::uint32_t, input::KeyEvent event)
{
    const bool teams = _page == Page::TeamSetup;
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_field == 1) {
            saveOptions();
            show(teams ? Page::Teams : Page::Clock);
            return false;
        }
        _field = 1;
        _dirty = true;
    } else if (const int change = changeOf(event); change != 0) {
        const Options before = _options;
        if (_field == 0) {
            changePlayers(_options, change);
        } else if (teams) {
            changeTeams(_options, change);
        } else {
            changeLimit(_options, change);
        }
        audio::play_ui_sfx(_options == before ? audio::UiSfx::Boundary : audio::UiSfx::Navigate);
        _dirty = true;
    }
    if (!_dirty) {
        return false;
    }
    _dirty = false;
    drawSetup(teams ? "Make teams" : "Turn clock",
              {{"Players", std::to_string(_options.players)},
               {teams ? "Teams" : "Time for each turn",
                teams ? std::to_string(_options.teams) : limitName(Limits[static_cast<std::size_t>(_options.limit)])}},
              _field, _field == 1);
    return true;
}

bool AppYourTurn::updateTeams(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::OkPressed && !_moving) {
        show(Page::Teams);
    }
    if (_moving) {
        screen_off::stayOn();
        const int shown = std::min(_options.players, static_cast<int>((now - _from) / PlayerMs));
        if (shown != _shown) {
            _shown = shown;
            _dirty = true;
            audio::play_note(static_cast<std::uint8_t>(70 + 2 * shown), 0.03F, 0.35F);
        }
        _moving = shown < _options.players;
    }
    if (!_dirty) {
        return false;
    }
    _dirty = false;
    drawTeams(_teams, _shown);
    return true;
}

/* ---------------------------------- Clock --------------------------------- */

bool AppYourTurn::updateClock(std::uint32_t now, input::KeyEvent event)
{
    const bool was_over = _clock.over();
    _clock.tick(now - _tick_at);
    _tick_at = now;
    if (event == input::KeyEvent::OkPressed || (event == input::KeyEvent::Next && _clock.paused())) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_clock.paused()) {
            _clock.togglePause();
        } else {
            _clock.next();
            _alarms = 0;
        }
        _dirty = true;
    } else if (event == input::KeyEvent::Next) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _clock.togglePause();
        _dirty = true;
    } else if (event == input::KeyEvent::Previous) {
        audio::play_ui_sfx(_clock.back() ? audio::UiSfx::Back : audio::UiSfx::Boundary);
        _alarms = 0;
        _dirty  = true;
    } else if (_clock.over() && !_clock.paused()) {
        if (!was_over) {
            _alarms = 0;
        }
        if (_alarms < MaximumAlarms && (_alarms == 0 || now - _alarm_at >= AlarmEveryMs)) {
            ++_alarms;
            _alarm_at = now;
            _dirty    = true;
            playTimeUp();
        }
    }
    if (!_clock.paused() && _clock.elapsed() < LongestTurnMs) {
        screen_off::stayOn();
    }

    const std::uint32_t second = _clock.limit() > 0 ? (_clock.left() + 999U) / 1000U : _clock.elapsed() / 1000U;
    if (second != _shown_second) {
        _shown_second = second;
        _dirty        = true;
        if (_clock.limit() > 0 && second >= 1 && second <= LastSeconds && event == input::KeyEvent::None) {
            audio::play_note(84, 0.03F, 0.35F);
        }
    }
    // The bar moves between the seconds too.
    const bool frame = !_clock.paused() && _clock.limit() > 0 && !_clock.over() && now - _drawn_at >= ClockFrameMs;
    if (!_dirty && !frame) {
        return false;
    }
    _dirty    = false;
    _drawn_at = now;
    if (_clock.paused()) {
        drawTotals(_clock);
    } else {
        drawClock(_clock);
    }
    return true;
}
