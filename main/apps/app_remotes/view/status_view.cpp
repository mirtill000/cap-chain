/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "status_view.h"

#include "theme.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int CenterX                    = 120;
constexpr int CircleY                    = 92;
constexpr int CircleRadius               = 34;
constexpr int RingTravel                 = 38;
constexpr std::uint32_t RingMs           = 1600;
constexpr std::uint32_t ListeningFrameMs = 33;
constexpr int RingCount                  = 2;
constexpr int BarX                       = 28;
constexpr int BarY                       = 80;
constexpr int BarWidth                   = 184;
constexpr int BarHeight                  = 28;
constexpr int TitleY                     = 176;
constexpr int CaptionY                   = 210;

const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont SmallTitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont CaptionFont{&font_noto_sans_semibold_16};

std::uint32_t mixColor(std::uint32_t from, std::uint32_t to, float mix)
{
    return uitk::color::blend_in_opacity(uitk::color::Rgb_t(to), uitk::color::Rgb_t(from), mix).toHex();
}

}  // namespace

namespace remotes {

StatusView::StatusView()
{
    _pop.springOptions().visualDuration      = 0.35F;
    _pop.springOptions().bounce              = 0.4F;
    _progress.springOptions().visualDuration = 0.35F;
    _progress.springOptions().bounce         = 0.1F;
    _pop.teleport(1.0F);
    _progress.teleport(0.0F);
}

void StatusView::setContent(StatusContent content)
{
    if (content == _content) {
        return;
    }
    if (content.kind != _content.kind) {
        _pop.teleport(0.7F);
        _pop.move(1.0F);
    }
    if (content.steps > 0) {
        _progress.move(static_cast<float>(content.step) / static_cast<float>(content.steps));
    }
    _content = std::move(content);
    _dirty   = true;
}

void StatusView::update(std::uint32_t now)
{
    _pop.update(static_cast<float>(now) / 1000.0F);
    _progress.update(static_cast<float>(now) / 1000.0F);
    const bool moving    = !_pop.done() || !_progress.done();
    const bool listening = _content.kind == StatusContent::Kind::Listening;
    if (moving || _dirty || (listening && now - _drawn_at >= ListeningFrameMs)) {
        _dirty    = moving;
        _drawn_at = now;
        draw(now);
        GetHAL().presentGfx();
    }
}

void StatusView::draw(std::uint32_t now)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(BackgroundColor);

    if (_content.kind == StatusContent::Kind::Running) {
        gfx::fillSmoothRoundRect(canvas, BarX, BarY, BarWidth, BarHeight, BarHeight / 2, TrackColor);
        const int width = static_cast<int>(std::lround(_progress.directValue() * BarWidth));
        gfx::fillSmoothRoundRect(canvas, BarX, BarY, std::clamp(width, BarHeight, BarWidth), BarHeight, BarHeight / 2,
                                 AccentColor);
    } else {
        if (_content.kind == StatusContent::Kind::Listening) {
            // Largest first: each ring covers the inside of the previous one.
            for (int ring = 0; ring < RingCount; ++ring) {
                const std::uint32_t time = (now + RingMs) % RingMs / RingCount +
                                           RingMs / RingCount * static_cast<std::uint32_t>(RingCount - 1 - ring);
                const float phase = static_cast<float>(time) / static_cast<float>(RingMs);
                gfx::fillSmoothCircle(canvas, CenterX, CircleY,
                                      CircleRadius + static_cast<int>(std::lround(phase * RingTravel)),
                                      mixColor(TrackColor, BackgroundColor, phase));
            }
        }
        const int radius = static_cast<int>(std::lround(_pop.directValue() * CircleRadius));
        gfx::fillSmoothCircle(canvas, CenterX, CircleY, radius, AccentColor);
        if (_content.kind == StatusContent::Kind::Success) {
            gfx::drawWideLine(canvas, CenterX - 14, CircleY + 1, CenterX - 4, CircleY + 11, 4, SurfaceColor);
            gfx::drawWideLine(canvas, CenterX - 4, CircleY + 11, CenterX + 15, CircleY - 10, 4, SurfaceColor);
        } else if (_content.kind == StatusContent::Kind::Failure) {
            gfx::fillSmoothRoundRect(canvas, CenterX - 4, CircleY - 18, 8, 23, 4, SurfaceColor);
            gfx::fillSmoothCircle(canvas, CenterX, CircleY + 14, 4, SurfaceColor);
        } else {
            gfx::fillSmoothCircle(canvas, CenterX, CircleY, 12, SurfaceColor);
        }
    }

    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(BackgroundColor);
    canvas.setTextColor(TextColor);
    canvas.setFont(canvas.textWidth(_content.title.c_str(), &TitleFont) <= 216 ? &TitleFont : &SmallTitleFont);
    canvas.drawString(_content.title.c_str(), CenterX, TitleY);
    canvas.setTextColor(SecondaryColor);
    canvas.setFont(&CaptionFont);
    canvas.drawString(_content.caption.c_str(), CenterX, CaptionY);
}

}  // namespace remotes
