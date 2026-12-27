/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_alarms.h"

#include "alarm_service.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/app_pet/pet_clock.h>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>
#include <vector>

using namespace alarms;

namespace {

constexpr std::uint32_t RefreshMs = 500;
constexpr std::uint32_t NoteMs    = 5000;
constexpr std::uint32_t MinuteMs  = 60 * 1000;
constexpr int BarX                = 28;
constexpr int BarWidth            = 184;
constexpr int BarHeight           = 14;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

std::string countdownText(std::uint32_t milliseconds)
{
    // It shows 0:00 only at the end.
    const unsigned seconds = (milliseconds + 999U) / 1000U;
    char text[16]          = {};
    std::snprintf(text, sizeof(text), "%u:%02u", seconds / 60U, seconds % 60U);
    return text;
}

std::string leftText(int minutes)
{
    if (minutes >= 24 * 60) {
        const int days = minutes / (24 * 60);
        return "in " + std::to_string(days) + (days == 1 ? " day" : " days");
    }
    const std::string rest = std::to_string(minutes % 60) + " min";
    return "in " + (minutes >= 60 ? std::to_string(minutes / 60) + " h " + rest : rest);
}

template <typename Value>
Value turn(Value value, int change, int count)
{
    return static_cast<Value>((static_cast<int>(value) + change + count) % count);
}

}  // namespace

AppAlarms::AppAlarms()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Alarm & Timer";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_alarms);
    app_info.userData = &_theme_color;
}

void AppAlarms::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppAlarms::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager   = {};
    _timer_minutes = service().saved().timerMinutes;
    _list          = std::make_unique<::view::ListView>(Theme);
    _note.clear();
    if (const auto missed = service().missed(); missed) {
        const int minute = static_cast<int>(*missed % (24 * 60));
        showNote("Missed " + timeText(minute / 60, minute % 60));
        service().clearMissed();
    }
    show(Page::List);
}

void AppAlarms::showNote(std::string note)
{
    _note     = std::move(note);
    _noted_at = GetHAL().millis();
}

void AppAlarms::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    switch (_page) {
        case Page::List:
            updateList(now, event);
            break;
        case Page::Timer:
            updateTimer(now, event);
            break;
        case Page::Alarm:
            updateAlarm(event);
            break;
        case Page::Style:
            updateStyle(event);
            break;
    }
}

void AppAlarms::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    _list.reset();
}

void AppAlarms::show(Page page)
{
    _page  = page;
    _dirty = true;
    if (page == Page::List) {
        refreshList();
        _list->redraw();
    }
}

/* ---------------------------------- List ---------------------------------- */

void AppAlarms::refreshList()
{
    const std::uint32_t now  = GetHAL().millis();
    _refreshed_at            = now;
    const auto& timer        = service().timer();
    const std::string left   = countdownText(timer.remaining(now));
    const std::int64_t clock = pet::secondsNow(-1);

    std::vector<::view::ListRow> rows;
    rows.push_back({"Timer",
                    timer.state() == Countdown::State::Running
                        ? left + " left"
                        : (timer.state() == Countdown::State::Paused ? "Paused at " + left
                                                                     : std::to_string(_timer_minutes) + " min"),
                    -1});
    for (const auto& alarm : service().saved().alarms) {
        std::string subtitle = alarm.on ? repeatName(alarm.repeat) : "Off";
        if (const auto minutes = minutesToRing(alarm, clock < 0 ? -1 : clock / 60); minutes) {
            subtitle += ", " + leftText(*minutes);
        }
        rows.push_back({timeText(alarm.hour, alarm.minute), std::move(subtitle), -1});
    }
    if (service().saved().alarms.size() < MaximumAlarms) {
        rows.push_back({"New alarm", "Up to " + std::to_string(MaximumAlarms), -1});
    }
    rows.push_back(
        {"Waking up",
         std::string(wakeUpName(service().saved().wakeUp)) + ", stop: " + stopWithName(service().saved().stopWith),
         -1});
    if (!_note.empty() && now - _noted_at >= NoteMs) {
        _note.clear();
    }
    _list->setHeader(clock < 0        ? "Set the clock first"
                     : !_note.empty() ? _note
                                      : (service().snoozing() ? "Rings again soon" : "Alarm & Timer"),
                     false);
    _list->setRows(std::move(rows));
}

void AppAlarms::updateList(std::uint32_t now, input::KeyEvent event)
{
    if (now - _refreshed_at >= RefreshMs) {
        refreshList();
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        const std::size_t selected = _list->selected();
        if (selected == 0) {
            show(Page::Timer);
            updateTimer(now, input::KeyEvent::None);
        } else if (selected ==
                   service().saved().alarms.size() + (service().saved().alarms.size() < MaximumAlarms ? 2 : 1)) {
            _style_field = StyleField::WakeUp;
            show(Page::Style);
            updateStyle(input::KeyEvent::None);
        } else {
            const bool saved = selected <= service().saved().alarms.size();
            editAlarm(saved ? std::optional<std::size_t>(selected - 1) : std::nullopt);
        }
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

/* ---------------------------------- Alarm --------------------------------- */

void AppAlarms::editAlarm(std::optional<std::size_t> index)
{
    _edited      = index;
    _draft       = index ? service().saved().alarms[*index] : Alarm{};
    _draft_state = _draft.on ? AlarmState::On : AlarmState::Off;
    _field       = Field::Hour;
    show(Page::Alarm);
    updateAlarm(input::KeyEvent::None);
}

void AppAlarms::updateAlarm(input::KeyEvent event)
{
    switch (event) {
        case input::KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            if (_field == Field::Hour) {
                leaveAlarm();
                show(Page::List);
                return;
            }
            _field = static_cast<Field>(static_cast<int>(_field) - 1);
            _dirty = true;
            break;
        case input::KeyEvent::OkPressed:
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            if (_field == Field::State) {
                saveAlarm();
                show(Page::List);
                return;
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
        drawAlarm();
        GetHAL().presentGfx();
    }
}

void AppAlarms::changeField(int change)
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
            _draft.repeat = turn(_draft.repeat, change, static_cast<int>(Repeat::Count));
            break;
        case Field::State:
            _draft_state = turn(_draft_state, change, _edited ? 3 : 2);
            break;
    }
}

void AppAlarms::saveAlarm()
{
    Saved saved = service().saved();
    _draft.on   = _draft_state == AlarmState::On;
    if (_draft_state == AlarmState::Delete) {
        saved.alarms.erase(saved.alarms.begin() + static_cast<std::ptrdiff_t>(*_edited));
    } else if (_edited) {
        saved.alarms[*_edited] = _draft;
    } else {
        saved.alarms.push_back(_draft);
    }
    if (!service().save(saved)) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        showNote("Not saved");
        return;
    }
    const std::int64_t clock = pet::secondsNow(-1);
    const auto minutes       = minutesToRing(_draft, clock < 0 ? -1 : clock / 60);
    if (_draft_state == AlarmState::Delete) {
        showNote("Deleted");
    } else {
        showNote(minutes ? "Rings " + leftText(*minutes) : "Saved");
    }
}

void AppAlarms::leaveAlarm()
{
    const Alarm original = _edited ? service().saved().alarms[*_edited] : Alarm{};
    if (_draft_state == AlarmState::Delete) {
        _draft_state = original.on ? AlarmState::On : AlarmState::Off;
    }
    _draft.on = _draft_state == AlarmState::On;
    if (!(_draft == original)) {
        saveAlarm();
    }
}

void AppAlarms::drawAlarm() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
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
        const auto color    = selected ? Theme.accent : Theme.surface;
        canvas.fillSmoothRoundRect(x, y, width, height, 18, color);
        text(font, value, x + width / 2, y + height / 2, selected ? 0xFFFFFFU : Theme.text, color);
    };

    const bool all_hours = GetHAL().deviceSettings().use24HourClock;
    char hour[4]         = {};
    char minute[4]       = {};
    std::snprintf(hour, sizeof(hour), all_hours ? "%02u" : "%u",
                  static_cast<unsigned>(all_hours ? _draft.hour : (_draft.hour + 11) % 12 + 1) % 100U);
    std::snprintf(minute, sizeof(minute), "%02u", static_cast<unsigned>(_draft.minute) % 100U);
    text(SmallFont, _edited ? "Alarm" : "New alarm", 120, 18, Theme.secondary, Theme.background);
    card(Field::Hour, ClockFont, hour, 16, 34, 96, 78);
    card(Field::Minute, ClockFont, minute, 128, 34, 96, 78);
    for (const int y : {62, 84}) {
        canvas.fillSmoothCircle(120, y, 4, Theme.text);
    }
    if (!all_hours) {
        text(SmallFont, _draft.hour < 12 ? "AM" : "PM", 204, 18, Theme.secondary, Theme.background);
    }
    card(Field::Repeat, TitleFont, repeatName(_draft.repeat), 16, 122, 208, 40);
    card(Field::State, TitleFont,
         _draft_state == AlarmState::On ? "On" : (_draft_state == AlarmState::Off ? "Off" : "Delete"), 16, 170, 208,
         40);
    text(SmallFont, _field == Field::State ? "OK to confirm" : "OK for the next", 120, 226, Theme.secondary,
         Theme.background);
}

/* ---------------------------------- Style --------------------------------- */

void AppAlarms::updateStyle(input::KeyEvent event)
{
    constexpr int FieldCount = 3;
    switch (event) {
        case input::KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            show(Page::List);
            return;
        case input::KeyEvent::OkPressed:
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            if (_style_field == StyleField::Try) {
                service().tryAlarm();
            }
            _style_field = turn(_style_field, 1, FieldCount);
            _dirty       = true;
            break;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next: {
            const int change = event == input::KeyEvent::Next ? 1 : -1;
            Saved saved      = service().saved();
            if (_style_field == StyleField::WakeUp) {
                saved.wakeUp = turn(saved.wakeUp, change, static_cast<int>(WakeUp::Count));
            } else if (_style_field == StyleField::StopWith) {
                saved.stopWith = turn(saved.stopWith, change, static_cast<int>(StopWith::Count));
            } else {
                audio::play_ui_sfx(audio::UiSfx::Boundary);
                break;
            }
            audio::play_ui_sfx(service().save(saved) ? audio::UiSfx::Navigate : audio::UiSfx::Boundary);
            _dirty = true;
            break;
        }
        default:
            break;
    }
    if (_dirty) {
        _dirty = false;
        drawStyle();
        GetHAL().presentGfx();
    }
}

void AppAlarms::drawStyle() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    const auto text = [&canvas](const lgfx::LVGLFont& font, const char* value, int y, std::uint32_t color,
                                std::uint32_t base) {
        canvas.setFont(&font);
        canvas.setTextColor(color);
        canvas.setBaseColor(base);
        canvas.drawString(value, 120, y);
    };
    const auto card = [&](StyleField field, const char* title, const char* value, int y) {
        const bool selected = field == _style_field;
        const auto color    = selected ? Theme.accent : Theme.surface;
        text(SmallFont, title, y - 13, Theme.secondary, Theme.background);
        canvas.fillSmoothRoundRect(16, y, 208, 40, 18, color);
        text(TitleFont, value, y + 20, selected ? 0xFFFFFFU : Theme.text, color);
    };
    const auto& saved = service().saved();
    card(StyleField::WakeUp, "Light and sound", wakeUpName(saved.wakeUp), 34);
    card(StyleField::StopWith, "To stop it", stopWithName(saved.stopWith), 104);
    card(StyleField::Try, "", "Try it", 162);
    text(SmallFont, _style_field == StyleField::Try ? "OK to ring now" : "Arrows change, OK goes on", 222,
         Theme.secondary, Theme.background);
}

/* ---------------------------------- Timer --------------------------------- */

void AppAlarms::updateTimer(std::uint32_t now, input::KeyEvent event)
{
    using State      = Countdown::State;
    auto& timer      = service().timer();
    const bool arrow = event == input::KeyEvent::Previous || event == input::KeyEvent::Next;
    const bool held  = event == input::KeyEvent::PreviousRepeat || event == input::KeyEvent::NextRepeat;
    const int change = event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat ? 1 : -1;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::List);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (timer.state() == State::Running) {
            timer.pause(now);
        } else if (timer.state() == State::Paused) {
            timer.resume(now);
        } else {
            timer.start(static_cast<std::uint32_t>(_timer_minutes) * MinuteMs, now);
            if (_timer_minutes != service().saved().timerMinutes) {
                Saved saved        = service().saved();
                saved.timerMinutes = _timer_minutes;
                service().save(saved);
            }
        }
        _dirty = true;
    } else if (arrow && timer.state() == State::Paused) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        timer.stop();
        _dirty = true;
    } else if (arrow || (held && timer.state() != State::Paused)) {
        if (arrow) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        }
        if (timer.state() == State::Stopped) {
            _timer_minutes = std::clamp(_timer_minutes + change, 1, MaximumTimerMinutes);
        } else {
            timer.addMinutes(change, now);
        }
        _dirty = true;
    }

    const std::uint32_t second = (timer.remaining(now) + 999U) / 1000U;
    if (_dirty || second != _shown_second) {
        _dirty        = false;
        _shown_second = second;
        drawTimer(now);
        GetHAL().presentGfx();
    }
}

void AppAlarms::drawTimer(std::uint32_t now) const
{
    using State       = Countdown::State;
    const auto& timer = service().timer();
    const State state = timer.state();
    auto& canvas      = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(state == State::Paused ? "Paused" : "Timer", 120, 30);

    const std::uint32_t left =
        state == State::Stopped ? static_cast<std::uint32_t>(_timer_minutes) * MinuteMs : timer.remaining(now);
    canvas.fillSmoothRoundRect(16, 54, 208, 92, 24, Theme.surface);
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&ClockFont);
    canvas.setTextColor(state == State::Paused ? Theme.secondary : Theme.text);
    canvas.drawString(countdownText(left).c_str(), 120, 98);

    canvas.fillSmoothRoundRect(BarX, 160, BarWidth, BarHeight, BarHeight / 2, Theme.track);
    const float part = state == State::Stopped || timer.total() == 0
                           ? 1.0F
                           : static_cast<float>(left) / static_cast<float>(timer.total());
    canvas.fillSmoothRoundRect(BarX, 160, std::max(BarHeight, static_cast<int>(std::lround(part * BarWidth))),
                               BarHeight, BarHeight / 2, Theme.accent);

    canvas.setBaseColor(Theme.background);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(
        state == State::Stopped ? "OK to start" : (state == State::Paused ? "OK to go on" : "OK to pause"), 120, 196);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(state == State::Paused ? "Arrows to clear" : "Arrows change the minutes", 120, 220);
}
