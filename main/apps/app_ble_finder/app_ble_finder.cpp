/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ble_finder.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/ble/ble_text.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <mooncake_log.h>
#include <utility>

using ble_finder::Theme;

namespace {

constexpr std::uint32_t FrameMs        = 33;
constexpr std::uint32_t ListRefreshMs  = 500;
constexpr std::uint32_t FindRefreshMs  = 100;
constexpr std::uint32_t NothingAfterMs = 6000;
constexpr std::uint32_t LostAfterMs    = 5000;
constexpr std::uint32_t SlowestBeepMs  = 1300;
constexpr std::uint32_t FastestBeepMs  = 130;
constexpr float WeakRssi               = -95.0F;
constexpr float StrongRssi             = -40.0F;

constexpr int CenterX        = 120;
constexpr int CenterY        = 122;
constexpr int LargestRadius  = 74;
constexpr int SmallestRadius = 16;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_20};

float closeness(int rssi)
{
    return std::clamp((static_cast<float>(rssi) - WeakRssi) / (StrongRssi - WeakRssi), 0.0F, 1.0F);
}

const char* distanceText(int rssi)
{
    return rssi >= -50 ? "Very close" : (rssi >= -65 ? "Close" : (rssi >= -80 ? "Not far" : "Far"));
}

}  // namespace

AppBleFinder::AppBleFinder()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "BLE Finder";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_ble_finder);
    app_info.userData = &_theme_color;
}

void AppBleFinder::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppBleFinder::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _devices.clear();
    _message   = common::bleProblem(GetHAL().startBleScan());
    _scanning  = _message.empty();
    _opened_at = GetHAL().millis();
    _finding   = false;
    _sound     = true;
    _list      = std::make_unique<::view::ListView>(Theme);

    _closeness.springOptions().visualDuration = 0.5F;
    _closeness.springOptions().bounce         = 0.15F;
    refresh();
}

void AppBleFinder::onRunning()
{
    if (_list == nullptr) {
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    if (_scanning && now - _refreshed_at >= (_finding ? FindRefreshMs : ListRefreshMs)) {
        refresh();
    }

    const auto event = _key_manager.update();
    if (_finding) {
        // It is read while walking.
        screen_off::stayOn();
        updateFinder(now, event);
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed && !_devices.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _target    = _devices[_list->selected()];
        _finding   = true;
        _beeped_at = now;
        _closeness.teleport(0.0F);
        refresh();
        updateFinder(now, input::KeyEvent::None);
        return;
    }
    _list->handleInput(event);
    _list->update(now);
}

void AppBleFinder::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _list.reset();
    std::vector<BleDevice>().swap(_devices);
    GetHAL().stopBleScan();
}

void AppBleFinder::refresh()
{
    const std::uint32_t now = GetHAL().millis();
    _refreshed_at           = now;
    if (_scanning) {
        _devices = GetHAL().bleDevices();
    }
    if (_finding) {
        const auto device = std::find_if(_devices.begin(), _devices.end(),
                                         [this](const BleDevice& other) { return other.address == _target.address; });
        if (device != _devices.end()) {
            _target = *device;
        } else {
            _target.ageMs = LostAfterMs;
        }
        _closeness.move(found() ? closeness(_target.rssi) : 0.0F);
        return;
    }

    std::vector<::view::ListRow> rows;
    for (const auto& device : _devices) {
        rows.push_back({common::bleName(device), std::to_string(device.rssi) + " dBm",
                        device.ageMs < LostAfterMs ? ::view::signalBars(device.rssi) : 0});
    }
    _list->setHeader(rows.empty() ? "Bluetooth LE" : "What to find?", _scanning);
    _list->setMessage(!_scanning ? _message : (now - _opened_at > NothingAfterMs ? "Nothing here" : "Listening..."));
    _list->setRows(std::move(rows));
}

bool AppBleFinder::found() const
{
    return _target.ageMs < LostAfterMs;
}

void AppBleFinder::updateFinder(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        _finding = false;
        refresh();
        _list->redraw();
        _list->update(now);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        _sound = !_sound;
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    }
    if (found()) {
        const float near = closeness(_target.rssi);
        const std::uint32_t interval =
            SlowestBeepMs - static_cast<std::uint32_t>(near * (SlowestBeepMs - FastestBeepMs));
        if (now - _beeped_at >= interval) {
            _beeped_at = now;
            if (_sound) {
                audio::play_tone(500 + static_cast<int>(near * 500.0F), 0.04F);
            }
        }
    }
    _closeness.update(static_cast<float>(now) / 1000.0F);
    if (now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        drawFinder(now);
        GetHAL().presentGfx();
    }
}

void AppBleFinder::drawFinder(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString(::view::fitText(canvas, &SmallFont, common::bleName(_target), 200).c_str(), CenterX, 20);

    const float level = std::clamp(_closeness.directValue(), 0.0F, 1.0F);
    // A short pulse with each beep.
    const float pulse = std::max(0.0F, 1.0F - static_cast<float>(now - _beeped_at) / 200.0F);
    const int radius  = SmallestRadius + static_cast<int>(std::lround(level * (LargestRadius - SmallestRadius)));
    gfx::fillSmoothCircle(canvas, CenterX, CenterY, LargestRadius + 6, Theme.track);
    gfx::fillSmoothCircle(canvas, CenterX, CenterY, LargestRadius, Theme.surface);
    if (found()) {
        gfx::fillSmoothCircle(canvas, CenterX, CenterY,
                              std::min(LargestRadius, radius + static_cast<int>(pulse * 5.0F)), Theme.accent);
    }

    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(found() ? distanceText(_target.rssi) : "Lost", CenterX, 218);
    canvas.setBaseColor(found() && radius > 34 ? Theme.accent : Theme.surface);
    canvas.setTextColor(found() && radius > 34 ? 0xFFFFFFU : Theme.text);
    if (found() && radius > 34) {
        canvas.drawString(std::to_string(_target.rssi).c_str(), CenterX, CenterY);
    }
    if (!_sound) {
        canvas.setFont(&SmallFont);
        canvas.setBaseColor(Theme.background);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString("Quiet", 212, 220);
    }
}
