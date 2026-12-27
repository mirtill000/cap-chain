/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_ble_trackers.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/ble/ble_text.h>
#include <apps/common/power_save/power_save.h>
#include <assets/assets.h>
#include <mooncake_log.h>
#include <utility>

using ble_trackers::Theme;

namespace {

constexpr std::uint32_t RefreshIntervalMs = 500;
constexpr std::uint32_t NothingAfterMs    = 10000;
constexpr std::uint32_t SilentAfterMs     = 15000;
constexpr std::size_t MaximumTrackers     = 32;

const char* networkName(BleTracker tracker)
{
    switch (tracker) {
        case BleTracker::FindMy:
            return "Find My";
        case BleTracker::FindHub:
            return "Find Hub";
        case BleTracker::SmartTag:
            return "SmartTag";
        case BleTracker::Tile:
            return "Tile";
        default:
            return "Tracker";
    }
}

const char* ownerText(TrackerOwner owner)
{
    return owner == TrackerOwner::Away ? "Away" : (owner == TrackerOwner::Near ? "Near" : "Unknown");
}

std::string durationText(std::uint32_t milliseconds)
{
    const std::uint32_t minutes = milliseconds / 60000U;
    return minutes == 0 ? "under 1 min" : std::to_string(minutes) + " min";
}

}  // namespace

AppBleTrackers::AppBleTrackers()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "BLE Trackers";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_ble_trackers);
    app_info.userData = &_theme_color;
}

void AppBleTrackers::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppBleTrackers::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _trackers.clear();
    _message   = common::bleProblem(GetHAL().startBleScan());
    _scanning  = _message.empty();
    _opened_at = GetHAL().millis();
    _list      = std::make_unique<::view::ListView>(Theme);
    refresh();
}

void AppBleTrackers::onRunning()
{
    if (_list == nullptr) {
        return;
    }

    power_save::keepRunning();
    const std::uint32_t now = GetHAL().millis();
    if (_scanning && now - _refreshed_at >= RefreshIntervalMs) {
        merge(now);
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
    } else if (event == input::KeyEvent::OkPressed && !_trackers.empty()) {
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

void AppBleTrackers::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _detail.reset();
    _list.reset();
    std::vector<Tracker>().swap(_trackers);
    GetHAL().stopBleScan();
}

void AppBleTrackers::merge(std::uint32_t now)
{
    for (const auto& device : GetHAL().bleDevices()) {
        if (device.tracker == BleTracker::None) {
            continue;
        }
        const auto known = std::find_if(_trackers.begin(), _trackers.end(), [&device](const Tracker& other) {
            return other.device.address == device.address;
        });
        if (known != _trackers.end()) {
            known->device    = device;
            known->lastHeard = now - device.ageMs;
        } else if (_trackers.size() < MaximumTrackers) {
            _trackers.push_back({device, now - device.ageMs, now - device.ageMs});
        }
    }
}

void AppBleTrackers::refresh()
{
    const std::uint32_t now = GetHAL().millis();
    _refreshed_at           = now;
    if (_detail != nullptr && _shown < _trackers.size()) {
        const auto& tracker = _trackers[_shown];
        _detail->setContent(
            {networkName(tracker.device.tracker),
             now - tracker.lastHeard < SilentAfterMs,
             tracker.device.rssi,
             {{"Owner", ownerText(tracker.device.owner)},
              {"Heard for", durationText(tracker.lastHeard - tracker.firstHeard)},
              {"Last heard", now - tracker.lastHeard < SilentAfterMs ? std::string("now")
                                                                     : durationText(now - tracker.lastHeard) + " ago"},
              {"ID", common::bleAddress(tracker.device)}}});
        return;
    }

    std::vector<::view::ListRow> rows;
    for (const auto& tracker : _trackers) {
        const bool silent         = now - tracker.lastHeard >= SilentAfterMs;
        const std::uint32_t heard = tracker.lastHeard - tracker.firstHeard;
        std::string text          = tracker.device.owner == TrackerOwner::Away   ? "Owner away"
                                    : tracker.device.owner == TrackerOwner::Near ? "Owner near"
                                                                                 : "Nearby";
        if (heard >= 60000U) {
            text += ", " + durationText(heard);
        }
        rows.push_back({networkName(tracker.device.tracker), silent ? "Gone" : std::move(text),
                        silent ? 0 : ::view::signalBars(tracker.device.rssi)});
    }
    _list->setHeader(
        rows.empty() ? "Trackers" : std::to_string(rows.size()) + (rows.size() == 1 ? " tracker" : " trackers"),
        _scanning);
    _list->setMessage(!_scanning ? _message : (now - _opened_at > NothingAfterMs ? "None nearby" : "Listening..."));
    _list->setRows(std::move(rows));
}
