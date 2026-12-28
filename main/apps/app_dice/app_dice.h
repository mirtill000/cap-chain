/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "view/view.h"

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/motion/shake.h>
#include <cstdint>
#include <memory>
#include <mooncake.h>

class AppDice : public mooncake::AppAbility {
public:
    AppDice();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    void changeCount(int direction);

    std::uint32_t _theme_color = dice::BackgroundColor;
    std::unique_ptr<dice::DiceView> _view;
    input::KeyManager _key_manager;
    motion::ShakeTrigger _shake;
};
