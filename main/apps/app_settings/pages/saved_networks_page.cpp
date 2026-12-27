/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "saved_networks_page.h"

#include "network_list.h"

#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <hal/hal.h>
#include <utility>

namespace settings {

SavedNetworksPage::SavedNetworksPage() : _list(networkTheme())
{
}

SavedNetworksPage::~SavedNetworksPage()
{
    ::view::getToastManager().clear();
}

void SavedNetworksPage::init()
{
    ::view::getToastManager().clear();
    refresh();
    _list.update(GetHAL().millis());
}

std::uint32_t SavedNetworksPage::transitionBackgroundColor() const
{
    return networkTheme().background;
}

void SavedNetworksPage::refresh()
{
    _names = GetHAL().savedWifiNames();
    std::vector<::view::ListRow> rows;
    for (std::size_t index = 0; index < _names.size(); ++index) {
        const bool asked = _confirming && index == _list.selected();
        rows.push_back({_names[index], asked ? "OK again to remove" : "OK to remove", -1});
    }
    _list.setHeader("Saved networks", false);
    _list.setMessage("None yet");
    _list.setRows(std::move(rows));
}

void SavedNetworksPage::handleInput(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        _result = SettingsPageResult::Applied;
        return;
    }
    if (event == input::KeyEvent::OkPressed && !_names.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_confirming) {
            const bool removed = GetHAL().removeSavedWifi(_names[_list.selected()]);
            ::view::pop_a_toast(removed ? "Removed" : "Not removed",
                                removed ? ::view::ToastType::Success : ::view::ToastType::Error);
        }
        _confirming = !_confirming;
        refresh();
    } else if (_list.handleInput(event)) {
        _confirming = false;
        refresh();
    }
}

void SavedNetworksPage::update(std::uint32_t currentTime)
{
    auto& toasts = ::view::getToastManager();
    if (toasts.update(currentTime) || toasts.hasPending()) {
        _list.redraw();
    }
    _list.update(currentTime);
}

}  // namespace settings
