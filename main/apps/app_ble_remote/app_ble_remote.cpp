/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ble_remote.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/ble/ble_text.h>
#include <apps/common/power_save/power_save.h>
#include <apps/common/screen_off/screen_off.h>
#include <array>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>
#include <utility>
#include <vector>

using ble_remote::Theme;

namespace {

constexpr std::uint32_t RefreshMs = 300;
constexpr std::uint32_t LitMs     = 160;

struct Key {
    const char* label = "";
    BleKey key        = BleKey::PlayPause;
    // Sent again while the button is held.
    bool repeats = false;
};

// Keys of PREV, OK and NEXT.
struct KeySet {
    const char* name;
    const char* hint;
    std::array<std::optional<Key>, 3> keys;
};

const std::array<KeySet, 4> KeySets = {{
    {"Music",
     "Tracks and pause",
     {{Key{"Back", BleKey::PreviousTrack}, Key{"Play", BleKey::PlayPause}, Key{"Next", BleKey::NextTrack}}}},
    {"Volume",
     "Down, mute, up",
     {{Key{"-", BleKey::VolumeDown, true}, Key{"Mute", BleKey::Mute}, Key{"+", BleKey::VolumeUp, true}}}},
    {"Slides",
     "Back, start, next",
     {{Key{"Back", BleKey::LeftArrow}, Key{"Start", BleKey::F5}, Key{"Next", BleKey::RightArrow}}}},
    // Phones take a picture with the volume button.
    {"Camera", "Takes a picture", {{std::nullopt, Key{"Shoot", BleKey::VolumeUp}, std::nullopt}}},
}};
constexpr std::size_t PairRow       = KeySets.size();
constexpr std::size_t ForgetRow     = PairRow + 1;

constexpr int PadY      = 84;
constexpr int PadWidth  = 66;
constexpr int PadHeight = 96;
constexpr int PadGap    = 9;
constexpr int PadX      = (240 - 3 * PadWidth - 2 * PadGap) / 2;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};

}  // namespace

AppBleRemote::AppBleRemote()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "BLE Remote";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_ble_remote);
    app_info.userData = &_theme_color;
}

void AppBleRemote::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppBleRemote::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _set         = -1;
    _lit         = -1;
    _connected   = false;
    _message     = common::bleProblem(GetHAL().startBleRemote());
    _list        = std::make_unique<::view::ListView>(Theme);
    refresh();
}

void AppBleRemote::onRunning()
{
    if (_list == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    if (now - _refreshed_at >= RefreshMs) {
        refresh();
    }
    const auto event = _key_manager.update();
    if (_set >= 0) {
        screen_off::useWakingPress();
        power_save::keepRunning();
        updateKeys(now, event);
    } else {
        updateMenu(now, event);
    }
}

void AppBleRemote::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _list.reset();
    GetHAL().stopBleRemote();
}

void AppBleRemote::refresh()
{
    _refreshed_at        = GetHAL().millis();
    const bool connected = GetHAL().isBleRemoteConnected();
    if (connected != _connected) {
        _connected = connected;
        _dirty     = true;
        audio::play_tone(connected ? 880 : 330, 0.08F);
    }

    std::vector<::view::ListRow> rows;
    if (_message.empty()) {
        for (const auto& set : KeySets) {
            rows.push_back({set.name, set.hint, -1});
        }
        rows.push_back(
            {"Pair new", GetHAL().isBleRemotePairing() ? "Choose \"Captain\" there" : "Phone or computer", -1});
        rows.push_back({"Forget all", "Paired devices", -1});
    }
    _list->setHeader(!_message.empty()               ? "BLE Remote"
                     : connected                     ? "Connected"
                     : GetHAL().isBleRemotePairing() ? "Pair with \"Captain\""
                                                     : "Waiting...",
                     _message.empty() && !connected);
    _list->setMessage(_message);
    _list->setRows(std::move(rows));
}

void AppBleRemote::updateMenu(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed && _message.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        const std::size_t row = _list->selected();
        if (row == PairRow) {
            GetHAL().setBleRemotePairing(true);
            refresh();
        } else if (row == ForgetRow) {
            if (!GetHAL().forgetBleRemotes()) {
                audio::play_ui_sfx(audio::UiSfx::Boundary);
            }
            refresh();
        } else {
            _set   = static_cast<int>(row);
            _lit   = -1;
            _dirty = true;
            updateKeys(now, input::KeyEvent::None);
            return;
        }
    } else {
        _list->handleInput(event);
    }
    _list->update(now);
}

void AppBleRemote::updateKeys(std::uint32_t now, input::KeyEvent event)
{
    using input::KeyEvent;
    const auto& keys = KeySets[static_cast<std::size_t>(_set)].keys;
    switch (event) {
        case KeyEvent::Home:
            audio::play_ui_sfx(audio::UiSfx::Back);
            _set = -1;
            _list->redraw();
            _list->update(now);
            return;
        case KeyEvent::Previous:
            press(0, now);
            break;
        case KeyEvent::OkPressed:
            press(1, now);
            break;
        case KeyEvent::Next:
            press(2, now);
            break;
        case KeyEvent::PreviousRepeat:
        case KeyEvent::NextRepeat: {
            // Half of the events: the volume would move too fast.
            const int pad = event == KeyEvent::PreviousRepeat ? 0 : 2;
            if (keys[static_cast<std::size_t>(pad)] && keys[static_cast<std::size_t>(pad)]->repeats && _lit < 0) {
                press(pad, now);
            }
            break;
        }
        default:
            break;
    }
    if (_lit >= 0 && static_cast<std::int32_t>(now - _lit_until) >= 0) {
        _lit   = -1;
        _dirty = true;
    }
    if (_dirty) {
        _dirty = false;
        drawKeys();
        GetHAL().presentGfx();
    }
}

void AppBleRemote::press(int pad, std::uint32_t now)
{
    const auto& key = KeySets[static_cast<std::size_t>(_set)].keys[static_cast<std::size_t>(pad)];
    if (!key || !GetHAL().sendBleKey(key->key)) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    _lit       = pad;
    _lit_until = now + LitMs;
    _dirty     = true;
}

void AppBleRemote::drawKeys() const
{
    const auto& set = KeySets[static_cast<std::size_t>(_set)];
    auto& canvas    = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(set.name, 120, 40);

    canvas.setFont(&TextFont);
    for (int pad = 0; pad < 3; ++pad) {
        const auto& key = set.keys[static_cast<std::size_t>(pad)];
        if (!key) {
            continue;
        }
        const int x      = PadX + pad * (PadWidth + PadGap);
        const int grow   = pad == _lit ? 4 : 0;
        const auto color = pad == _lit ? Theme.accent : Theme.surface;
        gfx::fillSmoothRoundRect(canvas, x - grow, PadY - grow, PadWidth + grow * 2, PadHeight + grow * 2, 18 + grow,
                                 color);
        canvas.setBaseColor(color);
        canvas.setTextColor(pad == _lit ? 0xFFFFFFU : (_connected ? Theme.text : Theme.track));
        canvas.drawString(key->label, x + PadWidth / 2, PadY + PadHeight / 2);
    }
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(_connected ? "Connected" : "Waiting...", 120, 212);
}
