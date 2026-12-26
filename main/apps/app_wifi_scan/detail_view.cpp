/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "detail_view.h"

#include <M5GFX.h>
#include <algorithm>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {

constexpr int CenterX    = 120;
constexpr int BarX       = 28;
constexpr int BarY       = 88;
constexpr int BarWidth   = 184;
constexpr int BarHeight  = 20;
constexpr int CardX      = 11;
constexpr int CardY      = 120;
constexpr int CardWidth  = 218;
constexpr int RowPitch   = 25;
constexpr int WeakRssi   = -95;
constexpr int StrongRssi = -35;

const lgfx::LVGLFont NameFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont RowFont{&font_noto_sans_semibold_14};

}  // namespace

namespace wifi_scan {

DetailView::DetailView()
{
    _level.springOptions().visualDuration = 0.5F;
    _level.springOptions().bounce         = 0.15F;
    _level.teleport(0.0F);
}

void DetailView::setNetwork(std::string name, std::string security, const WifiNetwork& network, int accessPoints,
                            bool received)
{
    _name          = std::move(name);
    _security      = std::move(security);
    _network       = network;
    _access_points = accessPoints;
    _received      = received;
    _level.move(
        !received ? 0.0F
                  : std::clamp(static_cast<float>(network.rssi - WeakRssi) / static_cast<float>(StrongRssi - WeakRssi),
                               0.0F, 1.0F));
}

void DetailView::update(std::uint32_t now)
{
    _level.update(static_cast<float>(now) / 1000.0F);
    draw(now);
    GetHAL().presentGfx();
}

void DetailView::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setFont(&NameFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(::view::fitText(canvas, &NameFont, _name, 176).c_str(), CenterX, 24);
    ::view::drawBusyDot(canvas, 222, 26, now, Theme.accent, Theme.background);
    canvas.setFont(&ValueFont);
    canvas.drawString(_received ? (std::to_string(_network.rssi) + " dBm").c_str() : "No signal", CenterX, 60);

    canvas.fillSmoothRoundRect(BarX, BarY, BarWidth, BarHeight, BarHeight / 2, Theme.track);
    const int width = static_cast<int>(std::lround(_level.directValue() * BarWidth));
    if (width > 2) {
        canvas.fillSmoothRoundRect(BarX, BarY, std::clamp(width, BarHeight, BarWidth), BarHeight, BarHeight / 2,
                                   Theme.accent);
    }

    char bssid[18] = {};
    const auto& id = _network.bssid;
    std::snprintf(bssid, sizeof(bssid), "%02X:%02X:%02X:%02X:%02X:%02X", id[0], id[1], id[2], id[3], id[4], id[5]);
    const std::pair<const char*, std::string> rows[] = {
        {"Security", _security},
        {"Channel", std::to_string(_network.channel)},
        {"Access points", std::to_string(_access_points)},
        {"BSSID", bssid},
    };
    canvas.fillSmoothRoundRect(CardX, CardY, CardWidth, 110, 16, Theme.surface);
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&RowFont);
    int y = CardY + 17;
    for (const auto& [label, value] : rows) {
        canvas.setTextDatum(lgfx::textdatum_t::middle_left);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString(label, CardX + 14, y);
        canvas.setTextDatum(lgfx::textdatum_t::middle_right);
        canvas.setTextColor(Theme.text);
        canvas.drawString(value.c_str(), CardX + CardWidth - 14, y);
        y += RowPitch;
    }
}

}  // namespace wifi_scan
