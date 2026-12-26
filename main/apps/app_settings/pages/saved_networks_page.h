/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "settings_page.h"

#include <apps/common/list_view/list_view.h>
#include <string>
#include <vector>

namespace settings {

// The networks the device connects to by itself. OK twice removes one.
class SavedNetworksPage final : public SettingsPage {
public:
    SavedNetworksPage();
    ~SavedNetworksPage() override;

    void init() override;
    void handleInput(input::KeyEvent event) override;
    void update(std::uint32_t currentTime) override;
    SettingsPageResult result() const override
    {
        return _result;
    }
    std::uint32_t transitionBackgroundColor() const override;

private:
    void refresh();

    SettingsPageResult _result = SettingsPageResult::Active;
    ::view::ListView _list;
    std::vector<std::string> _names;
    bool _confirming = false;
};

}  // namespace settings
