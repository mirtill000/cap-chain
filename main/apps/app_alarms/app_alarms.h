/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_editor.h"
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
#include <vector>

// Alarms and timers. They ring above any app while the device is on.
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
        NewTimer,
        Timer,
        Alarm,
        Style,
    };

    // What a row of the list is, with the number of the timer or of the alarm.
    struct Item {
        enum class Kind : std::uint8_t {
            Timer,
            NewTimer,
            Alarm,
            NewAlarm,
            Style,
        };

        Kind kind = Kind::NewTimer;
        int value = 0;

        bool operator==(const Item& other) const
        {
            return kind == other.kind && value == other.value;
        }
    };

    enum class StyleField : std::uint8_t {
        WakeUp,
        StopWith,
        Try,
    };

    void show(Page page);
    void refreshList();
    void openItem(const Item& item);
    void updateList(std::uint32_t now, input::KeyEvent event);
    void editAlarm(std::optional<std::size_t> index);
    void updateAlarm(input::KeyEvent event);
    void saveAlarm(bool deleted);
    // Takes the place of the title for a few seconds.
    void showNote(std::string note);
    void updateStyle(input::KeyEvent event);
    void drawStyle() const;
    void updateNewTimer(std::uint32_t now, input::KeyEvent event);
    void drawNewTimer() const;
    void startTimer(std::uint32_t now);
    void updateTimer(std::uint32_t now, input::KeyEvent event);
    void drawTimer(std::uint32_t now, const alarms::Countdown& timer) const;

    std::uint32_t _theme_color = alarms::Theme.background;
    input::KeyManager _key_manager;
    std::unique_ptr<::view::ListView> _list;
    std::vector<Item> _items;
    Page _page                  = Page::List;
    bool _dirty                 = true;
    std::uint32_t _refreshed_at = 0;
    std::string _note;
    std::uint32_t _noted_at = 0;

    std::optional<std::size_t> _edited;
    std::optional<alarms::AlarmEditor> _editor;

    StyleField _style_field = StyleField::WakeUp;

    // The one to start, then the one on the screen.
    std::size_t _timer_kind = 0;
    int _timer_minutes      = 10;
    bool _timer_named       = false;
    int _timer_id           = 0;
    std::string _timer_name;
    std::uint32_t _shown_second = 0;
};
