/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_beacons.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/ble/ble_text.h>
#include <assets/assets.h>
#include <mooncake_log.h>
#include <string_view>
#include <utility>

namespace {

constexpr std::uint32_t RefreshIntervalMs = 500;
constexpr std::uint32_t NothingAfterMs    = 10000;
constexpr std::uint32_t SilentAfterMs     = 6000;

const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};

std::string beaconName(const BleDevice& device)
{
    if (!device.name.empty()) {
        return device.name;
    }
    if (!device.beacon.url.empty()) {
        return "Web address";
    }
    return ble::kindName(device.beacon);
}

// Lines of whole words, or parts of the words that are too long. Returns the height of the next line.
int drawText(lgfx::LGFX_Sprite& canvas, std::string_view text, int y, int pitch)
{
    constexpr int Width = 204;
    while (!text.empty()) {
        std::size_t count = 0;
        std::size_t words = 0;
        while (count < text.size() && canvas.textWidth(std::string(text.substr(0, count + 1)).c_str()) <= Width) {
            ++count;
            if (count == text.size() || text[count] == ' ' || text[count - 1] == '-') {
                words = count;
            }
        }
        count = std::max<std::size_t>(words > 0 ? words : count, 1);
        canvas.drawString(std::string(text.substr(0, count)).c_str(), 120, y);
        text.remove_prefix(count);
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
        y += pitch;
    }
    return y;
}

}  // namespace

AppBeacons::AppBeacons()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Beacon Reader";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_beacons);
    app_info.userData = &_theme_color;
}

void AppBeacons::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppBeacons::onOpen()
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
    _list      = std::make_unique<::view::ListView>(beacons::Theme);
    refresh();
}

void AppBeacons::onRunning()
{
    if (_list == nullptr) {
        return;
    }

    const std::uint32_t now = GetHAL().millis();
    if (_scanning && now - _refreshed_at >= RefreshIntervalMs) {
        refresh();
    }

    const auto event = _key_manager.update();
    if (_detail != nullptr) {
        const bool turn =
            event == input::KeyEvent::OkPressed || event == input::KeyEvent::Previous || event == input::KeyEvent::Next;
        if (turn || (_explaining && event == input::KeyEvent::Home)) {
            _explaining = !_explaining;
            _explained  = false;
            audio::play_ui_sfx(event == input::KeyEvent::Home ? audio::UiSfx::Back : audio::UiSfx::Navigate);
        } else if (event == input::KeyEvent::Home) {
            audio::play_ui_sfx(audio::UiSfx::Back);
            _detail.reset();
            refresh();
            _list->redraw();
            return;
        }
        if (_explaining) {
            if (!std::exchange(_explained, true)) {
                drawExplanation();
                GetHAL().presentGfx();
            }
        } else {
            _detail->update(now);
        }
        return;
    }
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    } else if (event == input::KeyEvent::OkPressed && !_devices.empty()) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _shown      = _devices[_list->selected()];
        _explaining = false;
        _detail     = std::make_unique<::view::DetailView>(beacons::Theme);
        refresh();
        _detail->update(now);
        return;
    } else {
        _list->handleInput(event);
    }
    _list->update(now);
}

void AppBeacons::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _detail.reset();
    _list.reset();
    std::vector<BleDevice>().swap(_devices);
    GetHAL().stopBleScan();
}

void AppBeacons::refresh()
{
    const std::uint32_t now = GetHAL().millis();
    _refreshed_at           = now;
    if (_scanning) {
        _devices = GetHAL().bleDevices();
        _devices.erase(
            std::remove_if(_devices.begin(), _devices.end(),
                           [](const BleDevice& device) { return device.beacon.kind == ble::Beacon::Kind::None; }),
            _devices.end());
    }

    if (_detail != nullptr) {
        const auto found    = std::find_if(_devices.begin(), _devices.end(),
                                           [this](const BleDevice& other) { return other.address == _shown.address; });
        const bool received = found != _devices.end() && found->ageMs < SilentAfterMs;
        if (found != _devices.end()) {
            _shown = *found;
        }
        std::vector<std::pair<std::string, std::string>> rows = {
            {"Distance", received ? ble::distanceText(_shown.beacon, _shown.rssi) : "-"}};
        if (_shown.beacon.kind == ble::Beacon::Kind::IBeacon) {
            rows.emplace_back("Group", std::to_string(_shown.beacon.group));
            rows.emplace_back("Number", std::to_string(_shown.beacon.number));
        } else {
            rows.emplace_back("Kind", ble::kindName(_shown.beacon));
            rows.emplace_back("Address", _shown.privateAddress ? "Changes" : "Fixed");
        }
        rows.emplace_back("OK", "What it says");
        _detail->setContent({beaconName(_shown), received, _shown.rssi, std::move(rows)});
        return;
    }

    std::vector<::view::ListRow> rows;
    for (const auto& device : _devices) {
        const bool received = device.ageMs < SilentAfterMs;
        rows.push_back({beaconName(device),
                        received ? ble::distanceText(device.beacon, device.rssi) : std::string("No signal"),
                        received ? ::view::signalBars(device.rssi) : 0});
    }
    _list->setHeader(
        rows.empty() ? "Beacons" : std::to_string(rows.size()) + (rows.size() == 1 ? " beacon" : " beacons"),
        _scanning);
    _list->setMessage(!_scanning ? _message : (now - _opened_at > NothingAfterMs ? "No beacons here" : "Listening..."));
    _list->setRows(std::move(rows));
}

void AppBeacons::drawExplanation() const
{
    const auto& theme = beacons::Theme;
    auto& canvas      = GetHAL().gfxCanvas();
    canvas.fillScreen(theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(theme.background);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(theme.text);
    canvas.drawString(beaconName(_shown).c_str(), 120, 24);
    gfx::fillSmoothRoundRect(canvas, 10, 44, 220, 186, 18, theme.surface);
    canvas.setBaseColor(theme.surface);
    const auto& beacon = _shown.beacon;
    canvas.setFont(&SmallFont);
    canvas.setTextColor(theme.secondary);
    int y = drawText(canvas, beacon.url.empty() ? ble::idText(beacon) : beacon.url, 62, 18);
    canvas.setFont(&TextFont);
    canvas.setTextColor(theme.text);
    drawText(canvas, ble::explain(beacon), y > 62 ? y + 8 : 70, 21);
}
