/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "settings_page.h"

#include <apps/common/list_view/list_view.h>
#include <apps/common/network_join/network_join.h>
#include <hal/hal.h>
#include <optional>
#include <string>
#include <vector>

namespace settings {

// Chooses a network nearby, types its password and tries it before saving it.
class AddNetworkPage final : public SettingsPage {
public:
    AddNetworkPage();
    ~AddNetworkPage() override;

    void init() override;
    void handleInput(input::KeyEvent event) override;
    void update(std::uint32_t currentTime) override;
    SettingsPageResult result() const override
    {
        return _result;
    }
    std::uint32_t transitionBackgroundColor() const override;

private:
    void merge(const std::vector<WifiNetwork>& found);
    void choose();
    void refresh();
    void listen();

    SettingsPageResult _result = SettingsPageResult::Active;
    ::view::ListView _list;
    std::optional<NetworkJoin> _join;
    std::vector<WifiNetwork> _networks;
    std::vector<std::string> _saved;
    bool _scanning = false;
    bool _swept    = false;
};

}  // namespace settings
