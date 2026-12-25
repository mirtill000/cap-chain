/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "view/view.h"

#include <apps/common/key_manager/key_manager.h>
#include <cstdint>
#include <hal/hal.h>
#include <memory>
#include <mooncake.h>
#include <string>
#include <vector>

class AppUpdate : public mooncake::AppAbility {
public:
    AppUpdate();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Action : std::uint8_t {
        Check,
        Install,
        AskGoBack,
        GoBack,
        Cancel,
    };

    void run(Action action);
    void check();
    void updateConnection(std::uint32_t now);
    void refresh();
    void showMessage(std::string message);

    std::uint32_t _theme_color = update::BackgroundColor;
    std::unique_ptr<update::UpdateView> _view;
    input::KeyManager _key_manager;
    std::vector<Action> _actions;
    // Shown instead of the updater status until the next action.
    std::string _message;
    std::string _previous_version;
    int _selected                  = 0;
    bool _asking_go_back           = false;
    bool _connecting               = false;
    bool _wifi_started             = false;
    bool _restarting               = false;
    std::uint32_t _connect_started = 0;
    std::uint32_t _restart_at      = 0;
};
