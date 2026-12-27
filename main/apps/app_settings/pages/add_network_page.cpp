/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "add_network_page.h"

#include "network_list.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <utility>

namespace settings {

AddNetworkPage::AddNetworkPage() : _list(networkTheme())
{
}

AddNetworkPage::~AddNetworkPage()
{
    _join.reset();
    GetHAL().stopWifiScan();
    ::view::getToastManager().clear();
}

void AddNetworkPage::init()
{
    ::view::getToastManager().clear();
    _saved = GetHAL().savedWifiNames();
    listen();
    _list.update(GetHAL().millis());
}

std::uint32_t AddNetworkPage::transitionBackgroundColor() const
{
    return _join ? _join->background() : networkTheme().background;
}

void AddNetworkPage::listen()
{
    _swept    = false;
    _scanning = GetHAL().startWifiScan();
    refresh();
    _list.redraw();
}

void AddNetworkPage::merge(const std::vector<WifiNetwork>& found)
{
    // Rows keep their place, so that they do not move under the selector.
    for (const auto& network : found) {
        if (network.ssid.empty()) {
            continue;
        }
        const auto known = std::find_if(_networks.begin(), _networks.end(),
                                        [&network](const WifiNetwork& other) { return other.ssid == network.ssid; });
        if (known == _networks.end()) {
            _networks.push_back(network);
        } else if (network.bssid == known->bssid || network.rssi > known->rssi) {
            *known = network;
        }
    }
    if (!_swept) {
        std::sort(_networks.begin(), _networks.end(),
                  [](const WifiNetwork& a, const WifiNetwork& b) { return a.rssi > b.rssi; });
    }
    _swept = true;
}

void AddNetworkPage::refresh()
{
    std::vector<::view::ListRow> rows;
    for (const auto& network : _networks) {
        const char* detail = "Password";
        if (std::find(_saved.begin(), _saved.end(), network.ssid) != _saved.end()) {
            detail = "Saved";
        } else if (network.security == WifiSecurity::Open) {
            detail = "Open";
        } else if (NetworkJoin::refusal(network, {}) != nullptr) {
            detail = "Not supported";
        }
        rows.push_back({network.ssid, detail, ::view::signalBars(network.rssi)});
    }
    _list.setHeader("Add network", _scanning);
    _list.setMessage(!_scanning ? "Wi-Fi is busy" : (_swept ? "Nothing here" : "Listening..."));
    _list.setRows(std::move(rows));
}

void AddNetworkPage::choose()
{
    const auto& chosen = _networks[_list.selected()];
    if (const char* reason = NetworkJoin::refusal(chosen, _saved)) {
        NetworkJoin::showFailure(reason);
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    _scanning = false;
    _join.emplace(networkTheme());
    if (!_join->start(chosen)) {
        _join.reset();
        listen();
    }
}

void AddNetworkPage::handleInput(input::KeyEvent event)
{
    if (_join) {
        _join->handleInput(event);
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        _result = SettingsPageResult::Cancelled;
    } else if (event == input::KeyEvent::OkPressed && !_networks.empty()) {
        choose();
    } else {
        _list.handleInput(event);
    }
}

void AddNetworkPage::update(std::uint32_t currentTime)
{
    if (_result != SettingsPageResult::Active) {
        return;
    }
    if (_join) {
        _join->update(currentTime);
        if (_join->result() == NetworkJoin::Result::Active) {
            return;
        }
        if (_join->result() == NetworkJoin::Result::Saved) {
            _result = SettingsPageResult::Applied;
            return;
        }
        _join.reset();
        listen();
    }

    std::vector<WifiNetwork> found;
    if (GetHAL().takeWifiScan(found)) {
        merge(found);
        refresh();
    }
    auto& toasts = ::view::getToastManager();
    if (toasts.update(currentTime) || toasts.hasPending()) {
        _list.redraw();
    }
    _list.update(currentTime);
}

}  // namespace settings
