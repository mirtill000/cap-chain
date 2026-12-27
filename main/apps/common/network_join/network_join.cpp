/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "network_join.h"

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

NetworkJoin::NetworkJoin(const ::view::ListTheme& theme) : _theme(theme)
{
}

NetworkJoin::~NetworkJoin()
{
    GetHAL().stopWifiJoin();
}

const char* NetworkJoin::refusal(const WifiNetwork& network, const std::vector<std::string>& saved)
{
    if (network.ssid.empty()) {
        return "Hidden network";
    }
    if (!supported(network.security)) {
        return "Not supported";
    }
    const bool known = std::find(saved.begin(), saved.end(), network.ssid) != saved.end();
    return !known && saved.size() >= MaximumSavedWifi ? "Remove one first" : nullptr;
}

void NetworkJoin::showFailure(const char* message)
{
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    ::view::pop_a_toast(message, ::view::ToastType::Error);
}

bool NetworkJoin::start(const WifiNetwork& network)
{
    GetHAL().stopWifiScan();
    _name = network.ssid;
    if (network.security == WifiSecurity::Open) {
        return join({});
    }
    _typing = ::view::NameView::password(_theme, ::view::asciiText(_name), ShortestPassword, LongestPassword);
    _step   = Step::Type;
    return true;
}

bool NetworkJoin::join(const std::string& password)
{
    if (!GetHAL().startWifiJoin(_name, password)) {
        showFailure("Wi-Fi is busy");
        return false;
    }
    ::view::getToastManager().clear();
    _step  = Step::Try;
    _dirty = true;
    return true;
}

void NetworkJoin::handleInput(input::KeyEvent event)
{
    if (_step == Step::Done) {
        if (event == input::KeyEvent::Home || event == input::KeyEvent::OkPressed) {
            audio::play_ui_sfx(audio::UiSfx::Back);
            _result = Result::Saved;
        }
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        GetHAL().stopWifiJoin();
        ::view::getToastManager().clear();
        if (_step == Step::Try && _typing) {
            // Back to the password, as it was typed.
            _step = Step::Type;
            _typing->redraw();
        } else {
            _result = Result::Cancelled;
        }
        return;
    }
    if (_step == Step::Type && _typing->handleInput(event) == ::view::NameView::Result::Done) {
        join(_typing->name());
    }
}

void NetworkJoin::update(std::uint32_t now)
{
    if (_result != Result::Active) {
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
            showFailure(state == WifiJoin::WrongPassword
                            ? "Wrong password"
                            : (state == WifiJoin::NotFound ? "Not found" : "No connection"));
            if (!_typing) {
                _result = Result::Cancelled;
                return;
            }
            _step = Step::Type;
        }
    }
    if (_step != Step::Type) {
        if (std::exchange(_dirty, false)) {
            drawMessage();
            GetHAL().presentGfx();
        }
        return;
    }
    auto& toasts = ::view::getToastManager();
    if (toasts.update(now) || toasts.hasPending()) {
        _typing->redraw();
    }
    _typing->update(now);
}

std::uint32_t NetworkJoin::background() const
{
    return done() ? SuccessBackgroundColor : _theme.background;
}

void NetworkJoin::drawMessage() const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(background());
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(background());
    canvas.setTextColor(done() ? SuccessTextColor : _theme.text);
    canvas.setFont(&MessageFont);
    canvas.drawString(done() ? "Network saved!" : "Connecting to", 120, done() ? 120 : 106);
    if (!done()) {
        canvas.drawString(::view::fitText(canvas, &MessageFont, _name, 210).c_str(), 120, 134);
    }
}
