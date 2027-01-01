/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_lan_devices.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/connection/network_consent.h>
#include <apps/common/lan_device/lan_device_text.h>
#include <apps/common/moved_text/moved_text.h>
#include <assets/assets.h>
#include <cstdio>
#include <mooncake_log.h>
#include <utility>

using common::addressText;
using common::kindOf;
using common::titleOf;
using lan_devices::Theme;

namespace {

constexpr std::uint32_t RefreshMs = 400;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

std::string hardwareAddressText(const LanDevice& device)
{
    char text[18] = {};
    const auto& a = device.hardwareAddress;
    std::snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", a[0], a[1], a[2], a[3], a[4], a[5]);
    return text;
}

}  // namespace

AppLanDevices::AppLanDevices()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "LAN Devices";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_lan_devices);
    app_info.userData = &_theme_color;
}

void AppLanDevices::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLanDevices::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _devices.clear();
    _page  = Page::Connecting;
    _dirty = true;
    _list  = std::make_unique<::view::ListView>(Theme);
    _connection.start();
}

void AppLanDevices::onRunning()
{
    using State = common::Connection::State;
    if (_list == nullptr) {
        return;
    }
    _worker.poll();

    const std::uint32_t now = GetHAL().millis();
    const State previous    = _connection.state();
    const State state       = _connection.update();
    if (state != previous) {
        _dirty = true;
        if (state == State::Connected) {
            connected();
        } else if (_page != Page::Connecting) {
            GetHAL().stopLanScan();
            _detail.reset();
            _page = Page::Connecting;
        }
    }

    const auto event = _key_manager.update();
    if (_page == Page::List) {
        updateList(now, event);
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        if (_page == Page::Consent) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            // When it cannot be saved the question comes back next time.
            common::approveNetwork(GetHAL().getWifiStatus().ssid);
            search();
            return;
        }
        if (state == State::Failed || state == State::NotSetUp) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            _connection.start();
            _dirty = true;
        }
    }
    if (_dirty) {
        _dirty = false;
        drawMessage();
        GetHAL().presentGfx();
    }
}

void AppLanDevices::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    // The search uses the connection.
    GetHAL().stopLanScan();
    _connection.stop();
    _detail.reset();
    _list.reset();
    std::vector<LanDevice>().swap(_devices);
}

void AppLanDevices::connected()
{
    if (common::isNetworkApproved(GetHAL().getWifiStatus().ssid)) {
        search();
    } else {
        _page = Page::Consent;
    }
}

void AppLanDevices::search()
{
    _page = Page::List;
    _devices.clear();
    _network = GetHAL().getWifiStatus().ssid;
    _known.load(common::loadMovedText(common::SavedLanDevices));
    _learned = false;
    GetHAL().startLanScan();
    refresh();
    _list->redraw();
}

void AppLanDevices::refresh()
{
    _refreshed_at      = GetHAL().millis();
    _devices           = GetHAL().lanDevices();
    const int progress = GetHAL().lanScanProgress();
    if (progress >= 100 && !_learned) {
        _learned = true;
        learn();
    }
    if (_detail != nullptr && _shown < _devices.size()) {
        const auto& device     = _devices[_shown];
        const std::string kind = kindOf(device);
        // This bit marks an address that was not given by the maker.
        const bool random = (device.hardwareAddress[0] & 2U) != 0;
        _detail->setContent(
            {titleOf(device),
             true,
             0,
             {{"Type", (isNew(device) ? "New, " : "") + (kind.empty() ? "Unknown" : kind)},
              {"Name", device.name.empty() ? "Not shared"
                                           : (device.name.size() > 20 ? "See above" : ::view::asciiText(device.name))},
              {"MAC", hardwareAddressText(device)},
              {"MAC type", random ? "Private" : "From the maker"}},
             addressText(device)});
        return;
    }

    std::vector<::view::ListRow> rows;
    int found = 0;
    for (const auto& device : _devices) {
        const std::string kind = kindOf(device);
        const bool new_here    = isNew(device);
        found += new_here ? 1 : 0;
        rows.push_back(
            {titleOf(device), (new_here ? "New, " : "") + addressText(device) + (kind.empty() ? "" : ", " + kind), -1});
    }
    std::string header = std::to_string(rows.size()) + (rows.size() == 1 ? " device" : " devices");
    if (found > 0) {
        header += ", " + std::to_string(found) + " new";
    }
    _list->setHeader(progress < 100 ? "Searching " + std::to_string(progress) + "%" : header, progress < 100);
    _list->setMessage(progress < 100 ? "Searching..." : "Nothing here");
    _list->setRows(std::move(rows));
}

bool AppLanDevices::isNew(const LanDevice& device) const
{
    return !device.self && _known.isNew(_network, device.hardwareAddress);
}

// Next time they are not new. An unfinished search teaches nothing.
void AppLanDevices::learn()
{
    std::vector<lan_devices::HardwareAddress> addresses;
    for (const auto& device : _devices) {
        if (!device.self) {
            addresses.push_back(device.hardwareAddress);
        }
    }
    auto known = _known;
    known.learn(_network, addresses);
    if (!_network.empty()) {
        _worker.post([text = known.save()]() { return common::saveMovedText(common::SavedLanDevices, text); },
                     [this](bool saved) {
                         if (!saved) {
                             mclog::tagWarn(getAppInfo().name, "failed to save the known devices");
                         }
                     });
    }
}

void AppLanDevices::updateList(std::uint32_t now, input::KeyEvent event)
{
    if (now - _refreshed_at >= RefreshMs) {
        refresh();
    }
    if (_detail != nullptr) {
        if (event != input::KeyEvent::Home) {
            _detail->update(now);
            return;
        }
        audio::play_ui_sfx(audio::UiSfx::Back);
        _detail.reset();
        refresh();
        _list->redraw();
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    } else if (event == input::KeyEvent::OkPressed && !_devices.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _shown  = _list->selected();
        _detail = std::make_unique<::view::DetailView>(Theme);
        refresh();
        _detail->update(now);
        return;
    } else {
        _list->handleInput(event);
    }
    _list->update(now);
}

void AppLanDevices::drawMessage() const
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
        canvas.drawString("Look for devices on", 120, 62);
        gfx::fillSmoothRoundRect(canvas, 20, 84, 200, 46, 16, Theme.surface);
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
