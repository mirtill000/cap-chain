/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "settings_page.h"

#include <apps/common/list_view/list_view.h>
#include <apps/common/name_view/name_view.h>
#include <hal/hal.h>
#include <memory>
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
    enum class Step : std::uint8_t {
        Choose,
        Type,
        Try,
        Done,
    };

    void merge(const std::vector<WifiNetwork>& found);
    void choose();
    void refresh();
    void listen();
    void join(const std::string& password);
    void showFailure(const char* message);
    void drawMessage() const;

    SettingsPageResult _result = SettingsPageResult::Active;
    Step _step                 = Step::Choose;
    ::view::ListView _list;
    std::optional<::view::NameView> _typing;
    std::vector<WifiNetwork> _networks;
    std::vector<std::string> _saved;
    WifiNetwork _chosen;
    bool _scanning = false;
    bool _swept    = false;
    bool _dirty    = true;
};

}  // namespace settings
