/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "pet.h"
#include "pet_body.h"
#include "pet_draw.h"
#include "pet_games.h"
#include "pet_home.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/motion/motion_sensor.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace pet {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xEEE4D2,
    .surface    = 0xFDF9F0,
    .text       = 0x664D30,
    .secondary  = 0x9A8162,
    .accent     = 0xC79F6B,
    .track      = 0xDDCDB2,
};

}  // namespace pet

// A small creature that lives with the clock, also while the app is closed.
class AppPet : public mooncake::AppAbility {
public:
    AppPet();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Act : std::uint8_t {
        None,
        Eat,
        Hatch,
        Refuse,
    };

    enum class Page : std::uint8_t {
        Room,
        // The same room, with the games on the buttons.
        Games,
        Shop,
    };
    enum class Game : std::uint8_t {
        None,
        Ball,
        Berries,
        Cups,
    };

    void press(std::uint32_t now);
    void showPage(Page page, int selected = 0);
    void startGame(Game game, std::uint32_t now);
    void stepGame(float seconds, float tilt, std::uint32_t now);
    void chooseCup(int place);
    void updateShop(std::uint32_t now, input::KeyEvent event);
    void fillShop();
    void grow(std::uint32_t now);
    std::string status(std::uint32_t now) const;
    void warmEgg(std::uint32_t now);
    // What it does when the device moves.
    void move(std::uint32_t now);
    void endGame(std::uint32_t now);
    void begin(Act act, std::string message, std::uint32_t now);
    void save();
    pet::Pose pose(std::uint32_t now) const;
    void draw(std::uint32_t now);
    void drawBall(int x) const;
    void drawBerries() const;
    void drawCups() const;
    void drawStars(int x, std::uint32_t now) const;
    void drawMeters() const;
    void drawButtons();

    std::uint32_t _theme_color = pet::Theme.background;
    input::KeyManager _key_manager;
    pet::Pet _pet;
    pet::Body _body;
    motion::MotionSensor _sensor;
    pet::Berries _berries;
    pet::Cups _cups;
    std::unique_ptr<::view::ListView> _shop;
    Page _page = Page::Room;
    Game _game = Game::None;
    // The place under the selector, in Cups.
    int _cup = 1;
    Act _act = Act::None;
    std::string _message;
    int _selected             = 0;
    std::uint32_t _act_at     = 0;
    std::uint32_t _message_at = 0;
    std::uint32_t _moved_at   = 0;
    std::uint32_t _lived_at   = 0;
    std::uint32_t _drawn_at   = 0;
    uitk::AnimateValue _selector_x;
};
