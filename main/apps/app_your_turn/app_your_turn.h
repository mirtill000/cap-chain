/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "turn_rules.h"
#include "turn_view.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <apps/common/motion/shake.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mooncake.h>
#include <vector>

// For a group of friends: a coin, who goes first, the teams, and the time of each turn.
class AppYourTurn : public mooncake::AppAbility {
public:
    AppYourTurn();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Menu,
        Coin,
        Draw,
        TeamSetup,
        Teams,
        ClockSetup,
        Clock,
    };

    void show(Page page);
    void saveOptions();
    // The pages draw when it is needed. False when they do not have to.
    void updateMenu(std::uint32_t now, input::KeyEvent event);
    bool updateCoin(std::uint32_t now, input::KeyEvent event);
    bool updateDraw(std::uint32_t now, input::KeyEvent event);
    bool updateSetup(std::uint32_t now, input::KeyEvent event);
    bool updateTeams(std::uint32_t now, input::KeyEvent event);
    bool updateClock(std::uint32_t now, input::KeyEvent event);

    std::uint32_t _theme_color = your_turn::Theme.background;
    input::KeyManager _key_manager;
    std::unique_ptr<::view::ListView> _list;
    motion::ShakeTrigger _shake;
    Page _page  = Page::Menu;
    bool _dirty = true;
    your_turn::Options _options;
    your_turn::Options _saved;
    std::size_t _field = 0;

    // Of the coin and of the teams.
    bool _moving        = false;
    std::uint32_t _from = 0;
    std::unique_ptr<your_turn::Coin> _coin;
    bool _tails      = false;
    int _heads_count = 0;
    int _tails_count = 0;
    std::vector<std::vector<int>> _teams;
    int _shown = 0;

    your_turn::Draw _draw;
    bool _drawn = false;
    int _lit    = -1;

    your_turn::TurnClock _clock;
    std::uint32_t _tick_at      = 0;
    std::uint32_t _drawn_at     = 0;
    std::uint32_t _shown_second = 0;
    std::uint32_t _alarm_at     = 0;
    int _alarms                 = 0;
};
