/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "alarm_rules.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>

namespace alarms {

// The page of one alarm: time, repeat and whether it is on.
class AlarmEditor {
public:
    enum class Result : std::uint8_t {
        Editing,
        // Also when Home leaves after a change.
        Saved,
        Deleted,
        Unchanged,
    };

    AlarmEditor(const Alarm& alarm, bool added, const ::view::ListTheme& theme);

    // Draws when something changes.
    Result update(input::KeyEvent event);
    const Alarm& alarm() const
    {
        return _draft;
    }

private:
    enum class Field : std::uint8_t {
        Hour,
        Minute,
        Repeat,
        State,
    };

    enum class State : std::uint8_t {
        On,
        // Not for the reminder of a note.
        Off,
        // Only for a saved one.
        Delete,
    };

    Result finish(bool confirmed);
    void changeField(int change);
    void changeState(int change);
    const char* title() const;
    void draw() const;

    ::view::ListTheme _theme;
    Alarm _original;
    Alarm _draft;
    bool _added  = false;
    bool _dirty  = true;
    State _state = State::On;
    Field _field = Field::Hour;
};

}  // namespace alarms
