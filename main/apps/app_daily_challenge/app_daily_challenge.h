/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/scores/scores.h>
#include <cstdint>
#include <mooncake.h>

// One goal in one game for each day, the same for everyone.
class AppDailyChallenge : public mooncake::AppAbility {
public:
    AppDailyChallenge();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void draw() const;

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    scores::Daily _daily;
    std::int32_t _day         = 0;
    std::uint32_t _checked_at = 0;
    bool _dirty               = true;
};
