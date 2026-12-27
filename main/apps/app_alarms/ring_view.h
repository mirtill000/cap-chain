/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "stop_task.h"

#include <apps/app_pomodoro_timer/pomodoro_alarm.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/motion/motion_sensor.h>
#include <apps/common/worker/worker.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace alarms {

// Covers any app while it rings, then gives the picture back.
class RingView {
public:
    enum class Answer : std::uint8_t {
        None,
        Stop,
        // "5 more minutes".
        Later,
        // Nobody is here.
        Ignored,
    };

    struct Style {
        // Heard even when the volume is low or zero.
        bool loud = false;
        // Light and sound start low.
        bool gentle       = false;
        StopWith stopWith = StopWith::Button;
        // The voice note that OK plays.
        int note = NoNote;
        // The subtitle is a text to read, up to two lines.
        bool text = false;
    };

    RingView(std::string title, std::string subtitle, const Style& style, std::uint32_t now);
    ~RingView();

    RingView(const RingView&)            = delete;
    RingView& operator=(const RingView&) = delete;

    Answer update(std::uint32_t now);

private:
    bool playNote();
    void readNote();
    // False at the end of the note.
    bool feedNote();
    void draw(std::uint32_t elapsed);
    // Of light and sound, as time goes from 0 to 1.
    void setStrength(float time);

    Style _style;
    std::string _title;
    std::string _subtitle;
    PomodoroAlarm _sound;
    // To give back at the end.
    std::optional<int> _usual_volume;
    int _usual_light = 0;
    int _full_volume = 0;
    int _full_light  = 0;
    // Without an answer from the sensor OK stops it.
    std::optional<StopTask> _task;
    motion::MotionSensor _sensor;
    // The note is read in parts: the first one while it rings.
    common::Worker _worker;
    std::vector<std::int16_t> _part;
    std::uint32_t _next_block = 0;
    bool _read_all            = false;
    bool _playing             = false;
    input::KeyManager _key_manager;
    // The picture of the app, and this one: the canvas keeps its fonts and colors.
    std::unique_ptr<lgfx::LGFX_Sprite> _behind;
    std::unique_ptr<lgfx::LGFX_Sprite> _canvas;
    std::uint32_t _started_at = 0;
    std::uint32_t _drawn_at   = 0;
};

}  // namespace alarms
