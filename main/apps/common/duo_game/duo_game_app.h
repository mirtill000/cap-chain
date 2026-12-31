/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "duo_game.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/motion/motion_sensor.h>
#include <assets/gfx_image.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <string>

namespace duo {

struct GameInfo {
    const char* name            = "";
    const gfx_image_dsc_t* icon = nullptr;
    GameId id                   = GameId::None;
    // On the title, one line.
    const char* caption = "";
    Theme theme;
    // The device is held still before each round.
    bool motion = false;
};

// Title, search of the other device, instruction, game, result and another round. The radio is on only from the search.
class DuoGameApp : public mooncake::AppAbility {
public:
    explicit DuoGameApp(const GameInfo& info);

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

protected:
    virtual std::unique_ptr<DuoGame> createGame() = 0;

private:
    enum class State : std::uint8_t {
        Title,
        Searching,
        Hint,
        Calibrating,
        // This one is ready, the other one not yet.
        Waiting,
        Playing,
        Over,
        // The other one is gone, nobody was found, or the radio does not start.
        Alone,
        NoSensor,
    };

    void show(State state, std::uint32_t now);
    void press(std::uint32_t now);
    void search(std::uint32_t now);
    void hangUp();
    void talk(std::uint32_t now);
    void listen(std::uint32_t now);
    void meet(std::uint32_t now);
    void getReady(std::uint32_t now);
    void begin(std::uint32_t now);
    void play(std::uint32_t now, input::KeyEvent event);
    // Together with somebody: leaving also ends the game of the other one, so it is asked first.
    bool together() const;
    // Whether the game stands still, here or because the other one is being asked.
    bool paused() const
    {
        return _asking || _peer_paused;
    }
    void ask(bool asking, std::uint32_t now);
    void answer(input::KeyEvent event, std::uint32_t now);
    // The time of the game does not go on while it is paused.
    std::uint32_t gameTime(std::uint32_t now) const
    {
        return now - _paused_time;
    }
    void countFrame(std::uint32_t now);
    Round round() const;
    std::string partnerName() const;

    void draw(std::uint32_t now);
    void drawTitle(lgfx::LGFX_Sprite& canvas) const;
    void drawSearch(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const;
    void drawHint(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const;
    void drawCalibration(lgfx::LGFX_Sprite& canvas) const;
    void drawWaiting(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const;
    void drawQuestion(lgfx::LGFX_Sprite& canvas) const;
    void drawCard(lgfx::LGFX_Sprite& canvas, const std::string& caption, const std::string& title,
                  const char* button) const;

    GameInfo _info;
    std::unique_ptr<DuoGame> _game;
    Session _session;
    bool _radio = false;
    motion::MotionSensor _sensor;
    input::KeyManager _key_manager;
    State _state            = State::Title;
    std::uint32_t _since    = 0;
    std::uint32_t _tried_at = 0;
    std::uint32_t _drawn_at = 0;
    bool _dirty             = true;
    std::string _why;
    int _round       = 0;
    bool _ready      = false;
    bool _peer_ready = false;
    int _won         = 0;
    int _lost        = 0;

    std::uint32_t _last_tick = 0;
    float _pending           = 0.0F;
    bool _ok                 = false;
    bool _tapped             = false;
    bool _held               = false;
    bool _previous           = false;
    bool _next               = false;
    std::optional<std::uint32_t> _pressed_at;

    // "Leave the game?" is on the screen, with the choice on Stay or on Leave.
    bool _asking               = false;
    bool _leave                = false;
    std::uint32_t _asked_at    = 0;
    bool _peer_paused          = false;
    std::uint32_t _paused_time = 0;

    std::uint32_t _last_frame  = 0;
    std::uint32_t _frames      = 0;
    std::uint32_t _frame_time  = 0;
    std::uint32_t _worst_frame = 0;
};

}  // namespace duo
