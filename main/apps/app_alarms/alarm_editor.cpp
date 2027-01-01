/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "alarm_editor.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cstdio>
#include <hal/hal.h>
#include <string>

namespace {

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

int turn(int value, int change, int count)
{
    return (value + change + count) % count;
}

}  // namespace

namespace alarms {

AlarmEditor::AlarmEditor(const Alarm& alarm, bool added, const ::view::ListTheme& theme)
    : _theme(theme), _original(alarm), _draft(alarm), _added(added), _state(alarm.on ? State::On : State::Off)
{
}

AlarmEditor::Result AlarmEditor::update(input::KeyEvent event)
{
    switch (event) {
        case input::KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            if (_field == Field::Hour) {
                return finish(false);
            }
            _field = static_cast<Field>(static_cast<int>(_field) - 1);
            _dirty = true;
            break;
        case input::KeyEvent::OkPressed:
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            if (_field == Field::State) {
                return finish(true);
            }
            _field = static_cast<Field>(static_cast<int>(_field) + 1);
            _dirty = true;
            break;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            changeField(event == input::KeyEvent::Next ? 1 : -1);
            break;
        case input::KeyEvent::PreviousRepeat:
        case input::KeyEvent::NextRepeat:
            if (_field == Field::Hour || _field == Field::Minute) {
                changeField(event == input::KeyEvent::NextRepeat ? 1 : -1);
            }
            break;
        default:
            break;
    }
    if (_dirty) {
        _dirty = false;
        draw();
        GetHAL().presentGfx();
    }
    return Result::Editing;
}

// A deletion must be confirmed. Everything else is kept.
AlarmEditor::Result AlarmEditor::finish(bool confirmed)
{
    if (_state == State::Delete && confirmed) {
        return Result::Deleted;
    }
    _draft.on = _state == State::Delete ? _original.on : _state == State::On;
    return confirmed || !(_draft == _original) ? Result::Saved : Result::Unchanged;
}

void AlarmEditor::changeField(int change)
{
    _dirty = true;
    switch (_field) {
        case Field::Hour:
            _draft.hour = turn(_draft.hour, change, 24);
            break;
        case Field::Minute:
            _draft.minute = turn(_draft.minute, change, 60);
            break;
        case Field::Repeat:
            _draft.repeat =
                static_cast<Repeat>(turn(static_cast<int>(_draft.repeat), change, static_cast<int>(Repeat::Count)));
            break;
        case Field::State:
            changeState(change);
            break;
    }
}

void AlarmEditor::changeState(int change)
{
    do {
        _state = static_cast<State>(turn(static_cast<int>(_state), change, 3));
    } while ((_state == State::Off && _draft.note != NoNote) || (_state == State::Delete && _added));
}

const char* AlarmEditor::title() const
{
    if (_draft.note != NoNote) {
        return "Reminder";
    }
    return _added ? "New alarm" : "Alarm";
}

void AlarmEditor::draw() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(_theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const auto text = [&canvas](const lgfx::LVGLFont& font, const std::string& value, int x, int y, std::uint32_t color,
                                std::uint32_t base) {
        canvas.setFont(&font);
        canvas.setTextColor(color);
        canvas.setBaseColor(base);
        canvas.drawString(value.c_str(), x, y);
    };
    const auto card = [&](Field field, const lgfx::LVGLFont& font, const std::string& value, int x, int y, int width,
                          int height) {
        const bool selected = field == _field;
        const auto color    = selected ? _theme.accent : _theme.surface;
        gfx::fillSmoothRoundRect(canvas, x, y, width, height, 18, color);
        text(font, value, x + width / 2, y + height / 2, selected ? 0xFFFFFFU : _theme.text, color);
    };

    const bool all_hours = GetHAL().deviceSettings().use24HourClock;
    char hour[4]         = {};
    char minute[4]       = {};
    std::snprintf(hour, sizeof(hour), all_hours ? "%02u" : "%u",
                  static_cast<unsigned>(all_hours ? _draft.hour : (_draft.hour + 11) % 12 + 1) % 100U);
    std::snprintf(minute, sizeof(minute), "%02u", static_cast<unsigned>(_draft.minute) % 100U);
    text(SmallFont, title(), 120, 18, _theme.secondary, _theme.background);
    card(Field::Hour, ClockFont, hour, 16, 34, 96, 78);
    card(Field::Minute, ClockFont, minute, 128, 34, 96, 78);
    for (const int y : {62, 84}) {
        gfx::fillSmoothCircle(canvas, 120, y, 4, _theme.text);
    }
    if (!all_hours) {
        text(SmallFont, _draft.hour < 12 ? "AM" : "PM", 204, 18, _theme.secondary, _theme.background);
    }
    card(Field::Repeat, TitleFont, repeatName(_draft.repeat), 16, 122, 208, 40);
    card(Field::State, TitleFont, _state == State::On ? "On" : (_state == State::Off ? "Off" : "Delete"), 16, 170, 208,
         40);
    text(SmallFont, _field == Field::State ? "OK to confirm" : "OK for the next", 120, 226, _theme.secondary,
         _theme.background);
}

}  // namespace alarms
