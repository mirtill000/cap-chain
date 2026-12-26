/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ble_scan.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cstdio>
#include <mooncake_log.h>
#include <utility>

namespace {

constexpr std::uint32_t RefreshIntervalMs = 500;
constexpr std::uint32_t NothingAfterMs    = 6000;
constexpr std::uint32_t SilentAfterMs     = 6000;

// Bluetooth SIG company identifiers.
std::string companyName(int company)
{
    switch (company) {
        case -1:
            return "Unknown";
        case 0x0006:
            return "Microsoft";
        case 0x004C:
            return "Apple";
        case 0x0075:
            return "Samsung";
        case 0x00E0:
            return "Google";
        default: {
            char text[12] = {};
            std::snprintf(text, sizeof(text), "0x%04X", static_cast<unsigned>(company));
            return text;
        }
    }
}

std::string addressText(const BleDevice& device)
{
    char text[18] = {};
    const auto& a = device.address;
    std::snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", a[0], a[1], a[2], a[3], a[4], a[5]);
    return text;
}

std::string displayName(const BleDevice& device)
{
    if (!device.name.empty()) {
        return device.name;
    }
    const std::string address = addressText(device);
    return "No name " + address.substr(address.size() - 5);
}

}  // namespace

AppBleScan::AppBleScan()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "BLE Scan";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_ble_scan);
    app_info.userData = &_theme_color;
}

void AppBleScan::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppBleScan::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _devices.clear();
    _message.clear();
    switch (GetHAL().startBleScan()) {
        case BleScanStart::RadioBusy:
            _message = "Wi-Fi is busy";
            break;
        case BleScanStart::NoMemory:
            _message = "Not enough memory";
            break;
        case BleScanStart::Failed:
            _message = "Bluetooth failed";
            break;
        default:
            break;
    }
    _scanning  = _message.empty();
    _opened_at = GetHAL().millis();
    _list      = std::make_unique<::view::ListView>(ble_scan::Theme);
    refresh();
}

void AppBleScan::onRunning()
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
        _shown  = _devices[_list->selected()];
        _detail = std::make_unique<::view::DetailView>(ble_scan::Theme);
        refresh();
        _detail->update(now);
        return;
    } else {
        _list->handleInput(event);
    }
    _list->update(now);
}

void AppBleScan::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _detail.reset();
    _list.reset();
    std::vector<BleDevice>().swap(_devices);
    GetHAL().stopBleScan();
}

void AppBleScan::refresh()
{
    const std::uint32_t now = GetHAL().millis();
    _refreshed_at           = now;
    if (_scanning) {
        _devices = GetHAL().bleDevices();
    }

    if (_detail != nullptr) {
        const auto found    = std::find_if(_devices.begin(), _devices.end(),
                                           [this](const BleDevice& other) { return other.address == _shown.address; });
        const bool received = found != _devices.end() && found->ageMs < SilentAfterMs;
        if (found != _devices.end()) {
            _shown = *found;
        }
        _detail->setContent({displayName(_shown),
                             received,
                             _shown.rssi,
                             {{"Maker", companyName(_shown.company)},
                              {"Address", _shown.privateAddress ? "Changes" : "Fixed"},
                              {"Connectable", _shown.connectable ? "Yes" : "No"},
                              {"ID", addressText(_shown)}}});
        return;
    }

    std::vector<::view::ListRow> rows;
    for (const auto& device : _devices) {
        rows.push_back({displayName(device), std::to_string(device.rssi) + " dBm  " + companyName(device.company),
                        device.ageMs < SilentAfterMs ? ::view::signalBars(device.rssi) : 0});
    }
    _list->setHeader(
        rows.empty() ? "Bluetooth LE" : std::to_string(rows.size()) + (rows.size() == 1 ? " device" : " devices"),
        _scanning);
    _list->setMessage(!_scanning ? _message : (now - _opened_at > NothingAfterMs ? "Nothing here" : "Listening..."));
    _list->setRows(std::move(rows));
}
