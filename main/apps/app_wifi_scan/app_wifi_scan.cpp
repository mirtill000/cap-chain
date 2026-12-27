/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_wifi_scan.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cstdio>
#include <mooncake_log.h>
#include <utility>

namespace {

// Beacons are easily lost: keep a network for a few sweeps.
constexpr int MaximumMissed = 4;

const char* securityName(WifiSecurity security)
{
    switch (security) {
        case WifiSecurity::Open:
            return "Open";
        case WifiSecurity::Wep:
            return "WEP";
        case WifiSecurity::Wpa:
            return "WPA";
        case WifiSecurity::Wpa2:
            return "WPA2";
        case WifiSecurity::Wpa3:
            return "WPA3";
        case WifiSecurity::Enterprise:
            return "Enterprise";
        default:
            return "Other";
    }
}

std::string displayName(const WifiNetwork& network)
{
    return network.ssid.empty() ? "Hidden" : network.ssid;
}

}  // namespace

AppWifiScan::AppWifiScan()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Wi-Fi Scan";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_wifi_scan);
    app_info.userData = &_theme_color;
}

void AppWifiScan::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWifiScan::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _networks.clear();
    _swept    = false;
    _saved    = GetHAL().savedWifiNames();
    _list     = std::make_unique<::view::ListView>(wifi_scan::Theme);
    _scanning = GetHAL().startWifiScan();
    refresh();
}

void AppWifiScan::onRunning()
{
    if (_list == nullptr) {
        return;
    }

    std::vector<WifiNetwork> found;
    if (GetHAL().takeWifiScan(found)) {
        _swept = true;
        merge(found);
        refresh();
    }

    const auto event        = _key_manager.update();
    const std::uint32_t now = GetHAL().millis();
    if (_detail != nullptr) {
        updateDetail(event, now);
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    } else if (event == input::KeyEvent::OkPressed && !_networks.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _detail = std::make_unique<::view::DetailView>(wifi_scan::Theme);
        refresh();
        _detail->update(now);
        return;
    } else {
        _list->handleInput(event);
    }
    _list->update(now);
}

void AppWifiScan::updateDetail(input::KeyEvent event, std::uint32_t now)
{
    if (_join != nullptr) {
        _join->handleInput(event);
        _join->update(now);
        if (_join->result() == NetworkJoin::Result::Active) {
            return;
        }
        _join.reset();
        _saved    = GetHAL().savedWifiNames();
        _scanning = GetHAL().startWifiScan();
        refresh();
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        ::view::getToastManager().clear();
        _detail.reset();
        _list->redraw();
        _list->update(now);
        return;
    } else if (event == input::KeyEvent::OkPressed) {
        connect();
        if (_join != nullptr) {
            _join->update(now);
            return;
        }
    }
    ::view::getToastManager().update(now);
    _detail->update(now);
}

void AppWifiScan::connect()
{
    const auto& network = _networks[_list->selected()].strongest;
    if (NetworkJoin::refusal(network, _saved) != nullptr) {
        // The page tells why.
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    _join = std::make_unique<NetworkJoin>(wifi_scan::Theme);
    if (!_join->start(network)) {
        _join.reset();
        _scanning = GetHAL().startWifiScan();
    }
}

void AppWifiScan::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _join.reset();
    _detail.reset();
    _list.reset();
    ::view::getToastManager().clear();
    _saved.clear();
    std::vector<Network>().swap(_networks);
    GetHAL().stopWifiScan();
}

void AppWifiScan::merge(const std::vector<WifiNetwork>& found)
{
    std::vector<Network> sweep;
    for (const auto& network : found) {
        const auto same = std::find_if(sweep.begin(), sweep.end(), [&network](const Network& other) {
            // Hidden networks have no name in common: keep them apart.
            return !network.ssid.empty() && other.strongest.ssid == network.ssid &&
                   other.strongest.security == network.security;
        });
        if (same == sweep.end()) {
            sweep.push_back({network, 1, 0});
        } else {
            ++same->accessPoints;
            if (network.rssi > same->strongest.rssi) {
                same->strongest = network;
            }
        }
    }
    std::sort(sweep.begin(), sweep.end(),
              [](const Network& a, const Network& b) { return a.strongest.rssi > b.strongest.rssi; });

    // Known networks keep their place, so that rows do not move under the selector.
    for (auto& known : _networks) {
        ++known.missed;
    }
    for (auto& network : sweep) {
        const auto known = std::find_if(_networks.begin(), _networks.end(), [&network](const Network& other) {
            return other.strongest.ssid == network.strongest.ssid &&
                   other.strongest.security == network.strongest.security &&
                   (!network.strongest.ssid.empty() || other.strongest.bssid == network.strongest.bssid);
        });
        if (known == _networks.end()) {
            _networks.push_back(std::move(network));
        } else {
            *known = std::move(network);
        }
    }

    // Removing rows would change the network shown in the detail page.
    if (_detail == nullptr) {
        _networks.erase(std::remove_if(_networks.begin(), _networks.end(),
                                       [](const Network& network) { return network.missed >= MaximumMissed; }),
                        _networks.end());
    }
}

void AppWifiScan::refresh()
{
    std::vector<::view::ListRow> rows;
    for (const auto& network : _networks) {
        const auto& strongest = network.strongest;
        const bool saved      = std::find(_saved.begin(), _saved.end(), strongest.ssid) != _saved.end();
        rows.push_back({displayName(strongest),
                        "Ch " + std::to_string(strongest.channel) + "  " + securityName(strongest.security) +
                            (saved ? "  Saved" : ""),
                        network.missed > 0 ? 0 : ::view::signalBars(strongest.rssi)});
    }
    _list->setHeader(
        !_swept ? "Wi-Fi 2.4 GHz" : std::to_string(rows.size()) + (rows.size() == 1 ? " network" : " networks"),
        _scanning);
    _list->setMessage(!_scanning ? "Wi-Fi is busy" : (_swept ? "Nothing here" : "Listening..."));
    _list->setRows(std::move(rows));

    if (_detail != nullptr && _list->selected() < _networks.size()) {
        const auto& network = _networks[_list->selected()];
        const auto& id      = network.strongest.bssid;
        char bssid[18]      = {};
        std::snprintf(bssid, sizeof(bssid), "%02X:%02X:%02X:%02X:%02X:%02X", id[0], id[1], id[2], id[3], id[4], id[5]);
        const bool saved    = std::find(_saved.begin(), _saved.end(), network.strongest.ssid) != _saved.end();
        const char* refusal = NetworkJoin::refusal(network.strongest, _saved);
        _detail->setContent({displayName(network.strongest),
                             network.missed == 0,
                             network.strongest.rssi,
                             {{"Security", securityName(network.strongest.security)},
                              {"Channel", std::to_string(network.strongest.channel)},
                              {"Access points", std::to_string(network.accessPoints)},
                              {"BSSID", bssid}},
                             {},
                             refusal != nullptr ? refusal : (saved ? "OK for a new password" : "OK to connect"),
                             refusal == nullptr});
    }
}
