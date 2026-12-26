/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lan_ports.h"

#include "port_names.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/connection/network_consent.h>
#include <apps/common/lan_device/lan_device_text.h>
#include <assets/assets.h>
#include <mooncake_log.h>
#include <string>
#include <utility>

using lan_ports::Theme;

namespace {

constexpr std::uint32_t RefreshMs = 300;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

const char* serviceOf(std::uint16_t number)
{
    const auto port = std::find_if(lan_ports::Ports.begin(), lan_ports::Ports.end(),
                                   [number](const lan_ports::Port& other) { return other.number == number; });
    return port == lan_ports::Ports.end() ? "" : port->service;
}

}  // namespace

AppLanPorts::AppLanPorts()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "LAN Ports";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_lan_ports);
    app_info.userData = &_theme_color;
}

void AppLanPorts::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLanPorts::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _devices.clear();
    _page      = Page::Connecting;
    _shown     = 0;
    _searching = false;
    _dirty     = true;
    _connection.start();
}

void AppLanPorts::onRunning()
{
    using State             = common::Connection::State;
    const std::uint32_t now = GetHAL().millis();
    const State previous    = _connection.state();
    const State state       = _connection.update();
    if (state != previous) {
        _dirty = true;
        if (state == State::Connected) {
            connected();
        } else if (_page != Page::Connecting) {
            GetHAL().stopLanScan();
            GetHAL().stopPortCheck();
            _searching = false;
            _list.reset();
            _page = Page::Connecting;
        }
    }

    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_page == Page::Ports) {
            GetHAL().stopPortCheck();
            showDevices();
        } else {
            close();
            return;
        }
    } else if (event == input::KeyEvent::OkPressed) {
        if (_page == Page::Consent) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            // When it cannot be saved the question comes back next time.
            common::approveNetwork(GetHAL().getWifiStatus().ssid, common::NetworkUse::CheckPorts);
            search();
        } else if (_page == Page::Devices && !_devices.empty()) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            check();
        } else if (_page == Page::Ports && GetHAL().portCheckProgress() >= 100) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            check();
        } else if (_page == Page::Connecting && (state == State::Failed || state == State::NotSetUp)) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _connection.start();
            _dirty = true;
        }
    } else if (_list != nullptr) {
        _list->handleInput(event);
    }

    if (_list != nullptr) {
        if (now - _refreshed_at >= RefreshMs) {
            refresh();
        }
        _list->update(now);
    } else if (_dirty) {
        _dirty = false;
        drawMessage();
        GetHAL().presentGfx();
    }
}

void AppLanPorts::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    // Both use the connection.
    GetHAL().stopPortCheck();
    GetHAL().stopLanScan();
    _connection.stop();
    _list.reset();
    std::vector<LanDevice>().swap(_devices);
}

void AppLanPorts::connected()
{
    if (common::isNetworkApproved(GetHAL().getWifiStatus().ssid, common::NetworkUse::CheckPorts)) {
        search();
    } else {
        _page = Page::Consent;
    }
}

void AppLanPorts::search()
{
    _devices.clear();
    _shown     = 0;
    _searching = GetHAL().startLanScan();
    showDevices();
}

void AppLanPorts::showDevices()
{
    _page = Page::Devices;
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
    _list->select(_shown);
}

void AppLanPorts::check()
{
    // The devices found so far stay in the list.
    if (_page == Page::Devices) {
        _shown  = _list->selected();
        _device = _devices[_shown];
        GetHAL().stopLanScan();
        _searching = false;
    }
    std::vector<std::uint16_t> ports;
    ports.reserve(lan_ports::Ports.size());
    for (const auto& port : lan_ports::Ports) {
        ports.push_back(port.number);
    }
    if (!GetHAL().startPortCheck(_device.address, std::move(ports))) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    _page = Page::Ports;
    _list = std::make_unique<::view::ListView>(Theme);
    refresh();
}

void AppLanPorts::refresh()
{
    _refreshed_at = GetHAL().millis();
    std::vector<::view::ListRow> rows;
    if (_page == Page::Ports) {
        const int progress = GetHAL().portCheckProgress();
        for (const std::uint16_t port : GetHAL().openPorts()) {
            rows.push_back({"Port " + std::to_string(port), serviceOf(port), -1});
        }
        _list->setHeader(progress < 100 ? "Checking " + std::to_string(progress) + "%" : common::titleOf(_device),
                         progress < 100);
        _list->setMessage(progress < 100 ? "Checking..." : "No open ports");
        _list->setRows(std::move(rows));
        return;
    }

    if (_searching) {
        _devices   = GetHAL().lanDevices();
        _searching = GetHAL().lanScanProgress() < 100;
    }
    for (const auto& device : _devices) {
        const std::string kind = common::kindOf(device);
        rows.push_back({common::titleOf(device), common::addressText(device) + (kind.empty() ? "" : ", " + kind), -1});
    }
    _list->setHeader(_searching ? "Searching " + std::to_string(GetHAL().lanScanProgress()) + "%" : "Choose a device",
                     _searching);
    _list->setMessage(_searching ? "Searching..." : "Nothing here");
    _list->setRows(std::move(rows));
}

void AppLanPorts::drawMessage() const
{
    using State  = common::Connection::State;
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    if (_page == Page::Consent) {
        canvas.drawString("Check open ports on", 120, 62);
        canvas.fillSmoothRoundRect(20, 84, 200, 46, 16, Theme.surface);
        canvas.setBaseColor(Theme.surface);
        const std::string name = GetHAL().getWifiStatus().ssid;
        canvas.drawString(::view::fitText(canvas, &TitleFont, name.empty() ? "this network" : name, 176).c_str(), 120,
                          107);
        canvas.setBaseColor(Theme.background);
        canvas.setFont(&SmallFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("Only on networks you own", 120, 156);
        canvas.drawString("or may explore", 120, 178);
        canvas.drawString("OK to start", 120, 212);
        return;
    }
    const State state  = _connection.state();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    canvas.drawString(_connection.message(), 120, stopped ? 104 : 120);
    if (stopped) {
        canvas.setFont(&SmallFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("OK to retry", 120, 138);
    }
}
