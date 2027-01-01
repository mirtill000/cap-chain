/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_wifi_channels.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <cmath>
#include <mooncake_log.h>
#include <string>

using namespace wifi_channels;

namespace {

// Beacons are easily lost: keep a network for a few sweeps.
constexpr int MaximumMissed = 4;
// 30 pictures each second.
constexpr std::uint32_t FrameMs = 33;

constexpr int CardX       = 11;
constexpr int CardWidth   = 218;
constexpr int ChartY      = 42;
constexpr int ChartHeight = 122;
constexpr int BarBottom   = 138;
constexpr int BarMaximum  = 86;
constexpr int BarWidth    = 11;
constexpr int BarPitch    = 16;
constexpr int FirstBarX   = 120 - (ChannelCount - 1) * BarPitch / 2;
constexpr int InfoY       = 174;
constexpr int InfoHeight  = 55;
// Load of a full bar, unless a channel is even busier.
constexpr float FullLoad = 2.0F;

const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};

}  // namespace

AppWifiChannels::AppWifiChannels()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Wi-Fi Channels";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_wifi_channels);
    app_info.userData = &_theme_color;
}

void AppWifiChannels::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppWifiChannels::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _heard.clear();
    _channels = {};
    for (auto& bar : _bars) {
        bar.springOptions().visualDuration = 0.5F;
        bar.springOptions().bounce         = 0.15F;
        bar.teleport(0.0F);
    }
    _selected = 1;
    _swept    = false;
    _moved    = false;
    _scanning = GetHAL().startWifiScan();
}

void AppWifiChannels::onRunning()
{
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    const bool next = event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat;
    if (next || event == input::KeyEvent::Previous || event == input::KeyEvent::PreviousRepeat) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _selected = (_selected - 1 + (next ? 1 : ChannelCount - 1)) % ChannelCount + 1;
        _moved    = true;
    }

    std::vector<WifiNetwork> found;
    if (GetHAL().takeWifiScan(found)) {
        merge(found);
        std::vector<WifiNetwork> networks;
        for (const auto& heard : _heard) {
            networks.push_back(heard.network);
        }
        _channels       = measure(networks);
        float full_load = FullLoad;
        for (const auto& channel : _channels) {
            full_load = std::max(full_load, channel.load);
        }
        for (std::size_t index = 0; index < _bars.size(); ++index) {
            _bars[index].move(_channels[index].load / full_load);
        }
        _swept = true;
        if (!_moved) {
            _selected = quietest(_channels);
        }
    }

    const std::uint32_t now = GetHAL().millis();
    if (now - _drawn_at < FrameMs && event == input::KeyEvent::None) {
        return;
    }
    _drawn_at = now;
    for (auto& bar : _bars) {
        bar.update(static_cast<float>(now) / 1000.0F);
    }
    // The dot of the header moves for as long as the radio listens.
    draw(now);
    GetHAL().presentGfx();
}

void AppWifiChannels::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().stopWifiScan();
    std::vector<Heard>().swap(_heard);
}

void AppWifiChannels::merge(const std::vector<WifiNetwork>& found)
{
    for (auto& heard : _heard) {
        ++heard.missed;
    }
    for (const auto& network : found) {
        const auto known = std::find_if(_heard.begin(), _heard.end(), [&network](const Heard& other) {
            return other.network.bssid == network.bssid;
        });
        if (known == _heard.end()) {
            _heard.push_back({network, 0});
        } else {
            *known = {network, 0};
        }
    }
    _heard.erase(
        std::remove_if(_heard.begin(), _heard.end(), [](const Heard& heard) { return heard.missed >= MaximumMissed; }),
        _heard.end());
}

void AppWifiChannels::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&HeaderFont);
    canvas.setTextColor(Theme.secondary);
    const int best = quietest(_channels);
    canvas.drawString(_swept ? ("Quietest: " + std::to_string(best)).c_str() : "2.4 GHz channels", 20, 22);
    if (!_scanning) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_center);
        canvas.setFont(&TitleFont);
        canvas.setTextColor(Theme.text);
        canvas.drawString("Wi-Fi is busy", 120, 120);
        return;
    }
    ::view::drawBusyDot(canvas, 214, 24, now, Theme.accent, Theme.background);

    gfx::fillSmoothRoundRect(canvas, CardX, ChartY, CardWidth, ChartHeight, 16, Theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&SmallFont);
    canvas.setBaseColor(Theme.surface);
    for (int channel = 1; channel <= ChannelCount; ++channel) {
        const int x = FirstBarX + (channel - 1) * BarPitch;
        if (channel == _selected) {
            gfx::fillSmoothRoundRect(canvas, x - BarPitch / 2, ChartY + 6, BarPitch, ChartHeight - 12, 7, Theme.track);
        }
        const float level = std::clamp(_bars[static_cast<std::size_t>(channel - 1)].directValue(), 0.0F, 1.0F);
        const int height  = std::max(BarWidth / 2, static_cast<int>(std::lround(level * BarMaximum)));
        gfx::fillSmoothRoundRect(canvas, x - BarWidth / 2, BarBottom - height, BarWidth, height,
                                 std::min(5, height / 2), channel == best && _swept ? Theme.text : Theme.accent);
        if (channel % 5 == 1 || channel == ChannelCount) {
            canvas.setBaseColor(channel == _selected ? Theme.track : Theme.surface);
            canvas.setTextColor(Theme.secondary);
            canvas.drawString(std::to_string(channel).c_str(), x, BarBottom + 13);
        }
    }

    const auto& shown = _channels[static_cast<std::size_t>(_selected - 1)];
    gfx::fillSmoothRoundRect(canvas, CardX, InfoY, CardWidth, InfoHeight, 16, Theme.surface);
    canvas.setBaseColor(Theme.surface);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.setFont(&TitleFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(("Channel " + std::to_string(_selected)).c_str(), CardX + 14, InfoY + 18);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    std::string info = "Listening...";
    if (_swept && shown.networks == 0) {
        info = "No networks";
    } else if (_swept) {
        info = std::to_string(shown.networks) + (shown.networks == 1 ? " network, " : " networks, ") +
               std::to_string(shown.strongest) + " dBm";
    }
    canvas.drawString(info.c_str(), CardX + 14, InfoY + 39);
}
