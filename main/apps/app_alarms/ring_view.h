/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_pomodoro_timer/pomodoro_alarm.h>
#include <apps/common/key_manager/key_manager.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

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

    // A loud one is heard even when the volume is low or zero.
    RingView(std::string title, std::string subtitle, bool loud, std::uint32_t now);
    ~RingView();

    RingView(const RingView&)            = delete;
    RingView& operator=(const RingView&) = delete;

    Answer update(std::uint32_t now);

private:
    void draw(std::uint32_t elapsed);

    std::string _title;
    std::string _subtitle;
    PomodoroAlarm _sound;
    // To give back at the end.
    std::optional<int> _usual_volume;
    input::KeyManager _key_manager;
    // The picture of the app, and this one: the canvas keeps its fonts and colors.
    std::unique_ptr<lgfx::LGFX_Sprite> _behind;
    std::unique_ptr<lgfx::LGFX_Sprite> _canvas;
    std::uint32_t _started_at = 0;
    std::uint32_t _drawn_at   = 0;
};

}  // namespace alarms
