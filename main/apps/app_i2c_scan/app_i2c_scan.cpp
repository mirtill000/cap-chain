/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_i2c_scan.h"

#include "chip_names.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cstdio>
#include <mooncake_log.h>
#include <string>
#include <utility>
#include <vector>

using i2c_scan::Theme;

namespace {

// Units can be plugged in while it is open.
constexpr std::uint32_t RepeatMs = 1500;

std::string nameOf(std::uint8_t address)
{
    const auto chip = std::find_if(i2c_scan::Chips.begin(), i2c_scan::Chips.end(),
                                   [address](const i2c_scan::Chip& other) { return other.address == address; });
    return chip == i2c_scan::Chips.end() ? "Unknown" : "Maybe " + std::string(chip->name);
}

}  // namespace

AppI2cScan::AppI2cScan()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "I2C Scan";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_i2c_scan);
    app_info.userData = &_theme_color;
}

void AppI2cScan::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppI2cScan::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _list        = std::make_unique<::view::ListView>(Theme);
    _list->setHeader("Grove port", true);
    _list->setMessage("Searching...");
    _ready = GetHAL().beginGroveI2c();
    if (!_ready) {
        _list->setHeader("Grove port", false);
        _list->setMessage("Port not available");
        return;
    }
    scan(GetHAL().millis());
}

void AppI2cScan::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    _worker.poll();
    if (_ready && !_worker.busy() && now - _scanned_at >= RepeatMs) {
        scan(now);
    }
    _list->handleInput(event);
    _list->update(now);
}

void AppI2cScan::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    _worker.detach();
    GetHAL().endGroveI2c();
    _list.reset();
}

void AppI2cScan::scan(std::uint32_t now)
{
    _scanned_at = now;
    auto result = std::make_shared<GroveScan>();
    _worker.post(
        [result]() {
            *result = GetHAL().scanGroveI2c();
            return true;
        },
        [this, result](bool) { show(*result); });
}

void AppI2cScan::show(const GroveScan& scan)
{
    _scanned_at = GetHAL().millis();
    std::vector<::view::ListRow> rows;
    for (const std::uint8_t address : scan.addresses) {
        char text[8] = {};
        std::snprintf(text, sizeof(text), "0x%02X", address);
        rows.push_back({text, nameOf(address), -1});
    }
    std::string header = std::to_string(rows.size()) + (rows.size() == 1 ? " device" : " devices");
    if (rows.empty()) {
        header = "Grove port";
    } else if (scan.swapped) {
        header += ", swapped";
    }
    _list->setHeader(std::move(header), true);
    switch (scan.state) {
        case GroveState::Ready:
            _list->setMessage("Nothing found");
            break;
        case GroveState::LineLow:
            _list->setMessage("Not an I2C unit");
            break;
        case GroveState::Failed:
            _list->setMessage("Port not available");
            break;
    }
    _list->setRows(std::move(rows));
}
