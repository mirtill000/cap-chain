/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_wifi_guard.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/moved_text/moved_text.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using namespace wifi_guard;

namespace {

constexpr std::uint32_t RefreshMs = 1000;
constexpr int MaximumMissed       = 4;

std::string countText(int count, const char* one, const char* many)
{
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

}  // namespace

AppWifiGuard::AppWifiGuard()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Wi-Fi Guard";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_wifi_guard);
    app_info.userData = &_theme_color;
}

void AppWifiGuard::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWifiGuard::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _heard.clear();
    _watched.clear();
    _disconnections = {};
    _flood_channel  = 0;
    _swept          = false;
    _warned         = false;
    _trust          = Trust::load(common::loadMovedText(common::SavedTrustedWifi));
    _saved          = GetHAL().savedWifiNames();
    _list           = std::make_unique<::view::ListView>(Theme);
    _listening      = GetHAL().startWifiGuard();
    compareNetworks();
    refresh();
}

void AppWifiGuard::onRunning()
{
    if (_list == nullptr) {
        return;
    }

    _worker.poll();
    power_save::keepRunning();
    const std::uint32_t now = GetHAL().millis();
    WifiGuardReport report;
    if (GetHAL().takeWifiGuard(report)) {
        _swept = true;
        _disconnections.add(now, report.disconnections);
        if (report.disconnections > 0) {
            _flood_channel = report.busiestChannel;
        }
        merge(report.networks);
        compareNetworks();
        refresh();
        warn();
    } else if (now - _refreshed_at >= RefreshMs) {
        refresh();
    }

    const auto event = _key_manager.update();
    auto& shown      = _detail != nullptr ? *_detail : *_list;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_detail == nullptr) {
            close();
            return;
        }
        _detail.reset();
        refresh();
        _list->redraw();
        _list->update(now);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        if (_detail != nullptr) {
            toggle(_detail->selected());
        } else {
            open(_list->selected());
            return;
        }
    } else {
        shown.handleInput(event);
    }
    shown.update(now);
}

void AppWifiGuard::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().stopWifiScan();
    _detail.reset();
    _list.reset();
    std::vector<Heard>().swap(_heard);
    _watched.clear();
    _saved.clear();
    _trust = {};
}

void AppWifiGuard::merge(const std::vector<WifiNetwork>& found)
{
    for (auto& heard : _heard) {
        ++heard.missed;
    }
    for (const auto& network : found) {
        if (std::find(_saved.begin(), _saved.end(), network.ssid) == _saved.end()) {
            continue;
        }
        const auto known = std::find_if(_heard.begin(), _heard.end(), [&network](const Heard& other) {
            return other.network.bssid == network.bssid && other.network.ssid == network.ssid;
        });
        if (known == _heard.end()) {
            _heard.push_back({network, 0});
        } else {
            *known = {network, 0};
        }
    }
    // Rows must not move while the user is choosing one, and unknown access points stay visible.
    if (_detail == nullptr) {
        _heard.erase(std::remove_if(_heard.begin(), _heard.end(),
                                    [this](const Heard& heard) {
                                        return heard.missed >= MaximumMissed &&
                                               _trust.trusted(heard.network.ssid, heard.network.bssid);
                                    }),
                     _heard.end());
    }
}

void AppWifiGuard::compareNetworks()
{
    std::vector<WifiNetwork> networks;
    for (const auto& heard : _heard) {
        networks.push_back(heard.network);
    }
    _watched = compare(_saved, networks, _trust);
}

void AppWifiGuard::warn()
{
    const bool alarm = _disconnections.alarm(GetHAL().millis()) ||
                       std::any_of(_watched.begin(), _watched.end(), [](const Watched& item) { return item.alarm(); });
    if (alarm && !_warned) {
        screen_off::stayOn();
        audio::play_tone(880, 0.25F);
    }
    _warned = alarm;
}

void AppWifiGuard::refresh()
{
    const std::uint32_t now = GetHAL().millis();
    _refreshed_at           = now;
    if (_detail != nullptr) {
        const auto network =
            std::find_if(_watched.begin(), _watched.end(), [this](const Watched& item) { return item.ssid == _shown; });
        std::vector<::view::ListRow> rows;
        if (network != _watched.end()) {
            for (const auto& point : network->accessPoints) {
                std::string state = point.trusted ? "Trusted" : (network->learned ? "New" : "Not trusted");
                state += point.network.security == WifiSecurity::Open ? ", open, ch " : ", ch ";
                state += std::to_string(point.network.channel);
                rows.push_back({bssidText(point.network.bssid), std::move(state), -1});
            }
        }
        _detail->setHeader("OK to trust or not", _listening);
        _detail->setMessage(_listening ? "Not in range" : "Wi-Fi is busy");
        _detail->setRows(std::move(rows));
        return;
    }

    const int count  = _disconnections.lastMinute(now);
    const bool flood = _disconnections.alarm(now);
    bool alarm       = flood;
    std::vector<::view::ListRow> rows;
    if (_listening) {
        rows.push_back({flood ? "Disconnections!" : "Disconnections",
                        count == 0 ? "None in the last minute"
                                   : std::to_string(count) + " in a minute, ch " + std::to_string(_flood_channel),
                        -1});
        for (const auto& network : _watched) {
            alarm             = alarm || network.alarm();
            const int points  = static_cast<int>(network.accessPoints.size());
            std::string state = countText(points, "access point, trusted", "access points, trusted");
            if (points == 0) {
                state = _swept ? "Not in range" : "Listening...";
            } else if (!network.learned) {
                state = "Not checked yet, press OK";
            } else if (network.unknown > 0) {
                state = countText(network.unknown, "new access point!", "new access points!");
            }
            rows.push_back({network.ssid, std::move(state), -1});
        }
        if (_watched.empty()) {
            rows.push_back({"No saved networks", "Add yours in Settings", -1});
        }
    }
    _list->setHeader(!_swept ? "Listening..." : (alarm ? "Check this" : "All quiet"), _listening);
    _list->setMessage("Wi-Fi is busy");
    _list->setRows(std::move(rows));
}

void AppWifiGuard::open(std::size_t row)
{
    if (row == 0 || row > _watched.size()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    _shown  = _watched[row - 1].ssid;
    _detail = std::make_unique<::view::ListView>(Theme);
    refresh();
    _detail->update(GetHAL().millis());
}

void AppWifiGuard::toggle(std::size_t row)
{
    const auto network =
        std::find_if(_watched.begin(), _watched.end(), [this](const Watched& item) { return item.ssid == _shown; });
    if (network == _watched.end() || row >= network->accessPoints.size()) {
        return;
    }
    const auto point = network->accessPoints[row];
    if (!_trust.set(_shown, point.network.bssid, !point.trusted)) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    _worker.post([text = _trust.save()]() { return common::saveMovedText(common::SavedTrustedWifi, text); },
                 [this](bool saved) {
                     if (!saved) {
                         mclog::tagWarn(getAppInfo().name, "failed to save the trusted access points");
                     }
                 });
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    compareNetworks();
    refresh();
}
