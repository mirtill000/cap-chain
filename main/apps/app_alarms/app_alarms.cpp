/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_alarms.h"

#include "alarm_service.h"

#include <apps/common/gfx/smooth_shapes.h>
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

void drawText(const lgfx::LVGLFont& font, const char* text, int y, std::uint32_t color, std::uint32_t background)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&font);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text, 120, y);
}

// A value to choose, under its title.
void drawCard(const char* title, const char* value, int y, bool selected)
{
    const auto color = selected ? Theme.accent : Theme.surface;
    drawText(SmallFont, title, y - 13, Theme.secondary, Theme.background);
    gfx::fillSmoothRoundRect(GetHAL().gfxCanvas(), 16, y, 208, 40, 18, color);
    drawText(TitleFont, value, y + 20, selected ? 0xFFFFFFU : Theme.text, color);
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
    _key_manager = {};
    _list        = std::make_unique<::view::ListView>(Theme);
    _items.clear();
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
        case Page::NewTimer:
            updateNewTimer(now, event);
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
    const std::int64_t clock = pet::secondsNow(-1);

    using Kind = Item::Kind;
    std::vector<::view::ListRow> rows;
    std::vector<Item> items;
    const auto add = [&](const Item& item, std::string title, std::string subtitle) {
        items.push_back(item);
        rows.push_back({std::move(title), std::move(subtitle), -1});
    };
    for (const auto& timer : service().timers().all()) {
        const std::string left = countdownText(timer.countdown.remaining(now));
        add({Kind::Timer, timer.id}, timer.name,
            timer.countdown.state() == Countdown::State::Paused ? "Paused at " + left : left + " left");
    }
    if (!service().timers().full()) {
        add({Kind::NewTimer}, "New timer", "Up to " + std::to_string(Timers::Maximum) + " at once");
    }
    int number = 0;
    for (const auto& alarm : service().saved().alarms) {
        const Item item{Kind::Alarm, number++};
        std::string subtitle = alarm.on ? repeatName(alarm.repeat) : "Off";
        if (alarm.note != NoNote) {
            subtitle = "Note " + std::to_string(alarm.note + 1) + (alarm.on ? "" : ", off");
        } else if (!alarm.text.empty()) {
            // The time that is left would not fit.
            add(item, timeText(alarm.hour, alarm.minute), alarm.text);
            continue;
        }
        if (const auto minutes = minutesToRing(alarm, clock < 0 ? -1 : clock / 60); minutes) {
            subtitle += ", " + leftText(*minutes);
        }
        add(item, timeText(alarm.hour, alarm.minute), std::move(subtitle));
    }
    if (canAddAlarm(service().saved())) {
        add({Kind::NewAlarm}, "New alarm", "Up to " + std::to_string(MaximumAlarms));
    }
    add({Kind::Style}, "Waking up",
        std::string(wakeUpName(service().saved().wakeUp)) + ", stop: " + stopWithName(service().saved().stopWith));
    if (!_note.empty() && now - _noted_at >= NoteMs) {
        _note.clear();
    }
    _list->setHeader(clock < 0        ? "Set the clock first"
                     : !_note.empty() ? _note
                                      : (service().snoozing() ? "Rings again soon" : "Alarm & Timer"),
                     false);
    // A timer that starts or ends moves the rows: the selected one stays the same.
    const std::size_t selected = _list->selected();
    const auto found = selected < _items.size() ? std::find(items.begin(), items.end(), _items[selected]) : items.end();
    _list->setRows(std::move(rows));
    if (found != items.end() && found - items.begin() != static_cast<std::ptrdiff_t>(selected)) {
        _list->select(static_cast<std::size_t>(found - items.begin()));
    }
    _items = std::move(items);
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
        if (const std::size_t selected = _list->selected(); selected < _items.size()) {
            openItem(Item(_items[selected]));
        }
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

void AppAlarms::openItem(const Item& item)
{
    const std::uint32_t now = GetHAL().millis();
    switch (item.kind) {
        case Item::Kind::Timer:
            for (const auto& timer : service().timers().all()) {
                if (timer.id == item.value) {
                    _timer_id   = timer.id;
                    _timer_name = timer.name;
                }
            }
            show(Page::Timer);
            updateTimer(now, input::KeyEvent::None);
            break;
        case Item::Kind::NewTimer:
            _timer_kind    = service().saved().timerKind;
            _timer_minutes = service().saved().timerMinutes[_timer_kind];
            _timer_named   = false;
            show(Page::NewTimer);
            updateNewTimer(now, input::KeyEvent::None);
            break;
        case Item::Kind::Alarm:
            editAlarm(static_cast<std::size_t>(item.value));
            break;
        case Item::Kind::NewAlarm:
            editAlarm(std::nullopt);
            break;
        case Item::Kind::Style:
            _style_field = StyleField::WakeUp;
            show(Page::Style);
            updateStyle(input::KeyEvent::None);
            break;
    }
}

/* ---------------------------------- Alarm --------------------------------- */

void AppAlarms::editAlarm(std::optional<std::size_t> index)
{
    _edited = index;
    _editor.emplace(index ? service().saved().alarms[*index] : Alarm{}, !index, Theme);
    show(Page::Alarm);
    updateAlarm(input::KeyEvent::None);
}

void AppAlarms::updateAlarm(input::KeyEvent event)
{
    const auto result = _editor->update(event);
    if (result == AlarmEditor::Result::Editing) {
        return;
    }
    if (result != AlarmEditor::Result::Unchanged) {
        saveAlarm(result == AlarmEditor::Result::Deleted);
    }
    show(Page::List);
}

void AppAlarms::saveAlarm(bool deleted)
{
    Saved saved       = service().saved();
    const Alarm alarm = _editor->alarm();
    if (deleted) {
        if (_edited) {
            saved.alarms.erase(saved.alarms.begin() + static_cast<std::ptrdiff_t>(*_edited));
        }
    } else if (_edited) {
        saved.alarms[*_edited] = alarm;
    } else {
        saved.alarms.push_back(alarm);
    }
    if (!service().save(saved)) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        showNote("Not saved");
        return;
    }
    const std::int64_t clock = pet::secondsNow(-1);
    const auto minutes       = minutesToRing(alarm, clock < 0 ? -1 : clock / 60);
    if (deleted) {
        showNote("Deleted");
    } else {
        showNote(minutes ? "Rings " + leftText(*minutes) : "Saved");
    }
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
    GetHAL().gfxCanvas().fillScreen(Theme.background);
    const auto& saved = service().saved();
    drawCard("Light and sound", wakeUpName(saved.wakeUp), 34, _style_field == StyleField::WakeUp);
    drawCard("To stop it", stopWithName(saved.stopWith), 104, _style_field == StyleField::StopWith);
    drawCard("", "Try it", 162, _style_field == StyleField::Try);
    drawText(SmallFont, _style_field == StyleField::Try ? "OK to ring now" : "Arrows change, OK goes on", 222,
             Theme.secondary, Theme.background);
}

/* ---------------------------------- Timer --------------------------------- */

void AppAlarms::updateNewTimer(std::uint32_t now, input::KeyEvent event)
{
    const bool arrow = event == input::KeyEvent::Previous || event == input::KeyEvent::Next;
    const bool held  = event == input::KeyEvent::PreviousRepeat || event == input::KeyEvent::NextRepeat;
    const int change = event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat ? 1 : -1;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (!_timer_named) {
            show(Page::List);
            return;
        }
        _timer_named = false;
        _dirty       = true;
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_timer_named) {
            startTimer(now);
            return;
        }
        _timer_named = true;
        _dirty       = true;
    } else if (arrow && !_timer_named) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _timer_kind    = turn(_timer_kind, change, static_cast<int>(TimerKinds.size()));
        _timer_minutes = service().saved().timerMinutes[_timer_kind];
        _dirty         = true;
    } else if ((arrow || held) && _timer_named) {
        if (arrow) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        }
        _timer_minutes = std::clamp(_timer_minutes + change, 1, MaximumTimerMinutes);
        _dirty         = true;
    }
    if (_dirty) {
        _dirty = false;
        drawNewTimer();
        GetHAL().presentGfx();
    }
}

void AppAlarms::drawNewTimer() const
{
    GetHAL().gfxCanvas().fillScreen(Theme.background);
    drawText(TitleFont, "New timer", 24, Theme.secondary, Theme.background);
    drawCard("What for", TimerKinds[_timer_kind].name, 66, !_timer_named);
    drawCard("How long", (std::to_string(_timer_minutes) + " min").c_str(), 144, _timer_named);
    drawText(SmallFont, _timer_named ? "OK to start" : "Arrows change, OK goes on", 216, Theme.secondary,
             Theme.background);
}

void AppAlarms::startTimer(std::uint32_t now)
{
    _timer_name   = TimerKinds[_timer_kind].name;
    const auto id = service().timers().start(_timer_name, static_cast<std::uint32_t>(_timer_minutes) * MinuteMs, now);
    if (!id) {
        show(Page::List);
        return;
    }
    _timer_id   = *id;
    Saved saved = service().saved();
    if (saved.timerKind != _timer_kind || saved.timerMinutes[_timer_kind] != _timer_minutes) {
        saved.timerKind                 = _timer_kind;
        saved.timerMinutes[_timer_kind] = _timer_minutes;
        service().save(saved);
    }
    show(Page::List);
    _list->select(static_cast<std::size_t>(std::find(_items.begin(), _items.end(), Item{Item::Kind::Timer, _timer_id}) -
                                           _items.begin()));
    show(Page::Timer);
    updateTimer(now, input::KeyEvent::None);
}

void AppAlarms::updateTimer(std::uint32_t now, input::KeyEvent event)
{
    using State      = Countdown::State;
    auto* timer      = service().timers().find(_timer_id);
    const bool arrow = event == input::KeyEvent::Previous || event == input::KeyEvent::Next;
    const bool held  = event == input::KeyEvent::PreviousRepeat || event == input::KeyEvent::NextRepeat;
    const int change = event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat ? 1 : -1;
    if (timer == nullptr) {
        // It has rung.
        show(Page::List);
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::List);
        return;
    }
    const bool paused = timer->state() == State::Paused;
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (paused) {
            timer->resume(now);
        } else {
            timer->pause(now);
        }
        _dirty = true;
    } else if (arrow && paused) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        service().timers().remove(_timer_id);
        show(Page::List);
        return;
    } else if ((arrow || held) && !paused) {
        if (arrow) {
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        }
        timer->addMinutes(change, now);
        _dirty = true;
    }

    const std::uint32_t second = (timer->remaining(now) + 999U) / 1000U;
    if (_dirty || second != _shown_second) {
        _dirty        = false;
        _shown_second = second;
        drawTimer(now, *timer);
        GetHAL().presentGfx();
    }
}

void AppAlarms::drawTimer(std::uint32_t now, const Countdown& timer) const
{
    const bool paused = timer.state() == Countdown::State::Paused;
    auto& canvas      = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.secondary);
    const std::string name = ::view::fitText(canvas, &TitleFont, _timer_name, paused ? 130 : 210);
    canvas.drawString((paused ? name + ", paused" : name).c_str(), 120, 30);

    const std::uint32_t left = timer.remaining(now);
    gfx::fillSmoothRoundRect(canvas, 16, 54, 208, 92, 24, Theme.surface);
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&ClockFont);
    canvas.setTextColor(paused ? Theme.secondary : Theme.text);
    canvas.drawString(countdownText(left).c_str(), 120, 98);

    gfx::fillSmoothRoundRect(canvas, BarX, 160, BarWidth, BarHeight, BarHeight / 2, Theme.track);
    const float part = timer.total() == 0 ? 1.0F : static_cast<float>(left) / static_cast<float>(timer.total());
    gfx::fillSmoothRoundRect(canvas, BarX, 160, std::max(BarHeight, static_cast<int>(std::lround(part * BarWidth))),
                             BarHeight, BarHeight / 2, Theme.accent);

    canvas.setBaseColor(Theme.background);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(paused ? "OK to go on" : "OK to pause", 120, 196);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(paused ? "Arrows to clear" : "Arrows change the minutes", 120, 220);
}
