/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/scores/scores.h>
#include <array>
#include <cstddef>
#include <optional>
#include <cstdint>
#include <mooncake.h>

// Medals and records of all the games.
class AppTrophies : public mooncake::AppAbility {
public:
    AppTrophies();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    // Page 0 counts the medals, then one page for each game.
    void turnPage(int direction);
    void draw() const;
    void drawSummary() const;
    void drawGame(std::size_t index) const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    std::array<std::optional<int>, scores::AllGames.size()> _best{};
    int _page   = 0;
    bool _dirty = true;
};
