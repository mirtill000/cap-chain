/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "motion_game.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/motion/motion_sensor.h>
#include <assets/gfx_image.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace motion_game {

struct GameInfo {
    const char* name            = "";
    const gfx_image_dsc_t* icon = nullptr;
    // Where the record is saved. Empty for a game without points.
    const char* recordKey = "";
    // One line.
    const char* hint = "";
    Theme theme;
    // On the title of a game without points.
    const char* caption = "";
    // For the games that hold OK: PREV and NEXT together pause.
    bool pauseWithArrows = false;
    // For the flying games: PREV and NEXT choose the pitch under the instruction, that must stay above y 140.
    bool pitchOption = false;
};

// Title with the record, instruction, calibration, game, result. OK held for a second pauses.
class MotionGameApp : public mooncake::AppAbility {
public:
    explicit MotionGameApp(const GameInfo& info);

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

protected:
    virtual std::unique_ptr<MotionGame> createGame() = 0;

private:
    enum class State : std::uint8_t {
        Title,
        Hint,
        Calibrating,
        Playing,
        Paused,
        Over,
        NoSensor,
    };

    void show(State state, std::uint32_t now);
    void press(std::uint32_t now);
    void play(std::uint32_t now, input::KeyEvent event);
    void finish(std::uint32_t now);
    void countFrame(std::uint32_t now);
    int framesPerSecond() const;
    void draw(std::uint32_t now);
    void turnPage(int direction);
    void drawPitch(lgfx::LGFX_Sprite& canvas) const;
    bool hasRecord() const;
    void drawTitle(lgfx::LGFX_Sprite& canvas) const;
    void drawHint(lgfx::LGFX_Sprite& canvas, std::uint32_t now);
    void drawCalibration(lgfx::LGFX_Sprite& canvas) const;
    void drawCard(lgfx::LGFX_Sprite& canvas);

    GameInfo _info;
    std::unique_ptr<MotionGame> _game;
    motion::MotionSensor _sensor;
    input::KeyManager _key_manager;
    State _state         = State::Title;
    std::uint32_t _since = 0;
    int _title_page      = 0;
    bool _inverted_pitch = false;
    std::optional<int> _record;
    bool _new_record = false;
    // Achieved by the last game.
    std::string _news;
    bool _dirty              = true;
    std::uint32_t _last_tick = 0;
    float _pending           = 0.0F;
    // Presses that no step has seen.
    bool _ok       = false;
    bool _tapped   = false;
    bool _previous = false;
    bool _next     = false;
    std::optional<std::uint32_t> _held_since;
    uitk::AnimateValue _card;

    // Frames drawn in a row while playing.
    std::uint32_t _last_frame  = 0;
    std::uint32_t _frames      = 0;
    std::uint32_t _frame_time  = 0;
    std::uint32_t _worst_frame = 0;
};

}  // namespace motion_game
