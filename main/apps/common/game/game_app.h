/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "game.h"

#include <assets/gfx_image.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <optional>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace game {

struct GameInfo {
    const char* name            = "";
    const gfx_image_dsc_t* icon = nullptr;
    // Where the record is saved.
    const char* recordKey = "";
    // Where a game left halfway is saved. Empty when it always starts again.
    const char* savedKey = "";
    const char* hint     = "";
    bool lowerIsBetter   = false;
    // The game draws the whole screen while playing.
    bool ownHeader = false;
    Theme theme;
};

class GameApp : public mooncake::AppAbility {
public:
    explicit GameApp(const GameInfo& info);

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

protected:
    virtual std::unique_ptr<Game> createGame() = 0;

private:
    enum class State : std::uint8_t {
        Ready,
        Playing,
        Paused,
        Over,
    };

    void play(std::uint32_t now);
    void finish(std::uint32_t now);
    void saveGame() const;
    void showCard();
    void draw();
    void drawHeader(lgfx::LGFX_Sprite& canvas) const;
    void drawCard(lgfx::LGFX_Sprite& canvas);
    void countFrame(std::uint32_t now);

    GameInfo _info;
    std::unique_ptr<Game> _game;
    input::KeyManager _key_manager;
    State _state = State::Ready;
    std::optional<int> _record;
    bool _new_record = false;
    // Achieved by the last game.
    std::string _news;
    bool _resumed              = false;
    bool _dirty                = true;
    std::uint32_t _last_tick   = 0;
    std::uint32_t _accumulated = 0;
    std::uint32_t _over_since  = 0;
    uitk::AnimateValue _card;

    // Frames drawn in a row while playing.
    std::uint32_t _last_frame  = 0;
    std::uint32_t _frames      = 0;
    std::uint32_t _frame_time  = 0;
    std::uint32_t _worst_frame = 0;
};

}  // namespace game
