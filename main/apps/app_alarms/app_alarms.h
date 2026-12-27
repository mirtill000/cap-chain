/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_rules.h"
#include "alarm_theme.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>

// Alarms and a timer. They ring above any app while the device is on.
class AppAlarms : public mooncake::AppAbility {
public:
    AppAlarms();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        List,
        Timer,
        Alarm,
        Style,
    };

    enum class StyleField : std::uint8_t {
        WakeUp,
        StopWith,
        Try,
    };

    enum class Field : std::uint8_t {
        Hour,
        Minute,
        Repeat,
        State,
    };

    enum class AlarmState : std::uint8_t {
        On,
        Off,
        // Only for a saved alarm.
        Delete,
    };

    void show(Page page);
    void refreshList();
    void updateList(std::uint32_t now, input::KeyEvent event);
    void editAlarm(std::optional<std::size_t> index);
    void updateAlarm(input::KeyEvent event);
    void changeField(int change);
    void saveAlarm();
    // Home keeps what was changed, except a deletion that was not confirmed.
    void leaveAlarm();
    // Takes the place of the title for a few seconds.
    void showNote(std::string note);
    void drawAlarm() const;
    void updateStyle(input::KeyEvent event);
    void drawStyle() const;
    void updateTimer(std::uint32_t now, input::KeyEvent event);
    void drawTimer(std::uint32_t now) const;

    std::uint32_t _theme_color = alarms::Theme.background;
    input::KeyManager _key_manager;
    std::unique_ptr<::view::ListView> _list;
    Page _page                  = Page::List;
    bool _dirty                 = true;
    std::uint32_t _refreshed_at = 0;
    std::string _note;
    std::uint32_t _noted_at = 0;

    std::optional<std::size_t> _edited;
    alarms::Alarm _draft;
    AlarmState _draft_state = AlarmState::On;
    Field _field            = Field::Hour;

    StyleField _style_field = StyleField::WakeUp;

    int _timer_minutes          = 10;
    std::uint32_t _shown_second = 0;
};
