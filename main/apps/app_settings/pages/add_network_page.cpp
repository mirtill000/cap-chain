/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "add_network_page.h"

#include "network_list.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <utility>

namespace {

constexpr std::uint32_t SuccessBackgroundColor = 0xD3FFCB;
constexpr std::uint32_t SuccessTextColor       = 0x37672D;
constexpr std::size_t ShortestPassword         = 8;
constexpr std::size_t LongestPassword          = 63;

const lgfx::LVGLFont MessageFont{&font_noto_sans_semibold_20};

// The Wi-Fi driver refuses WEP and the first WPA with the settings of the original station.
bool supported(WifiSecurity security)
{
    return security == WifiSecurity::Open || security == WifiSecurity::Wpa2 || security == WifiSecurity::Wpa3;
}

}  // namespace

namespace settings {

AddNetworkPage::AddNetworkPage() : _list(networkTheme())
{
}

AddNetworkPage::~AddNetworkPage()
{
    GetHAL().stopWifiScan();
    GetHAL().stopWifiJoin();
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
    return _step == Step::Done ? SuccessBackgroundColor : networkTheme().background;
}

void AddNetworkPage::listen()
{
    _step     = Step::Choose;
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
        } else if (!supported(network.security)) {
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
    _chosen          = _networks[_list.selected()];
    const bool known = std::find(_saved.begin(), _saved.end(), _chosen.ssid) != _saved.end();
    if (!supported(_chosen.security)) {
        showFailure("Not supported");
        return;
    }
    if (!known && _saved.size() >= MaximumSavedWifi) {
        showFailure("Remove one first");
        return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    if (_chosen.security == WifiSecurity::Open) {
        join({});
        return;
    }
    GetHAL().stopWifiScan();
    _scanning = false;
    _typing =
        ::view::NameView::password(networkTheme(), ::view::asciiText(_chosen.ssid), ShortestPassword, LongestPassword);
    _step = Step::Type;
}

void AddNetworkPage::join(const std::string& password)
{
    GetHAL().stopWifiScan();
    _scanning = false;
    if (GetHAL().startWifiJoin(_chosen.ssid, password)) {
        ::view::getToastManager().clear();
        _step  = Step::Try;
        _dirty = true;
        return;
    }
    if (!_typing) {
        listen();
    }
    showFailure("Wi-Fi is busy");
}

void AddNetworkPage::showFailure(const char* message)
{
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    ::view::pop_a_toast(message, ::view::ToastType::Error);
}

void AddNetworkPage::handleInput(input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_step == Step::Choose || _step == Step::Done) {
            _result = _step == Step::Done ? SettingsPageResult::Applied : SettingsPageResult::Cancelled;
            return;
        }
        GetHAL().stopWifiJoin();
        if (_step == Step::Try && _typing) {
            // Back to the password, as it was typed.
            _step = Step::Type;
            _typing->redraw();
            return;
        }
        _typing.reset();
        listen();
        return;
    }
    if (_step == Step::Choose) {
        if (event == input::KeyEvent::OkPressed && !_networks.empty()) {
            choose();
        } else {
            _list.handleInput(event);
        }
    } else if (_step == Step::Type && _typing->handleInput(event) == ::view::NameView::Result::Done) {
        join(_typing->name());
    }
}

void AddNetworkPage::update(std::uint32_t currentTime)
{
    if (_result != SettingsPageResult::Active) {
        return;
    }
    if (_step == Step::Try) {
        const WifiJoin state = GetHAL().wifiJoin();
        if (state == WifiJoin::Saved) {
            GetHAL().stopWifiJoin();
            _typing.reset();
            _step  = Step::Done;
            _dirty = true;
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        } else if (state != WifiJoin::Trying) {
            GetHAL().stopWifiJoin();
            if (_typing) {
                _step = Step::Type;
            } else {
                listen();
            }
            showFailure(state == WifiJoin::WrongPassword
                            ? "Wrong password"
                            : (state == WifiJoin::NotFound ? "Not found" : "No connection"));
        }
    }
    if (_step == Step::Try || _step == Step::Done) {
        if (std::exchange(_dirty, false)) {
            drawMessage();
            GetHAL().presentGfx();
        }
        return;
    }

    auto& toasts             = ::view::getToastManager();
    const bool toast_changed = toasts.update(currentTime) || toasts.hasPending();
    if (_step == Step::Type) {
        if (toast_changed) {
            _typing->redraw();
        }
        _typing->update(currentTime);
        return;
    }
    std::vector<WifiNetwork> found;
    if (GetHAL().takeWifiScan(found)) {
        merge(found);
        refresh();
    }
    if (toast_changed) {
        _list.redraw();
    }
    _list.update(currentTime);
}

void AddNetworkPage::drawMessage() const
{
    const bool done                = _step == Step::Done;
    const std::uint32_t background = transitionBackgroundColor();
    auto& canvas                   = GetHAL().gfxCanvas();
    canvas.fillScreen(background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(background);
    canvas.setTextColor(done ? SuccessTextColor : networkTheme().text);
    canvas.setFont(&MessageFont);
    canvas.drawString(done ? "Network saved!" : "Connecting to", 120, done ? 120 : 106);
    if (!done) {
        canvas.drawString(::view::fitText(canvas, &MessageFont, _chosen.ssid, 210).c_str(), 120, 134);
    }
}

}  // namespace settings
