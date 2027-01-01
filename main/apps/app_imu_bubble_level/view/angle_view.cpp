/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "angle_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <string>

using motion_game::write;

namespace {

constexpr int Middle  = 120;
constexpr int CenterY = 128;

// Same colors as the level.
constexpr std::uint32_t BackgroundColor = 0xFFA879;
constexpr std::uint32_t SurfaceColor    = 0xFDFCE7;
constexpr std::uint32_t TickColor       = 0xD37744;
constexpr std::uint32_t LabelColor      = 0x994D24;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont PartFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont AngleFont{&font_noto_sans_semibold_64};

}  // namespace

namespace view {

void AngleView::draw(lgfx::LGFX_Sprite& canvas) const
{
    // From left to right over half a circle.
    const auto place = [](float degrees, float radius) {
        return motion_game::around(degrees - 90.0F, radius, Middle, CenterY);
    };
    const float degrees = _meter.degrees();
    canvas.setTextSize(1);
    canvas.fillScreen(BackgroundColor);
    gfx::fillArc(canvas, Middle, CenterY, 104, 78, 180.0F, 360.0F, SurfaceColor);
    gfx::fillArc(canvas, Middle, CenterY, 104, 78, 180.0F, 180.0F + std::max(0.5F, degrees), LabelColor);
    for (int mark = 0; mark <= 12; ++mark) {
        const auto at   = static_cast<float>(mark) * 15.0F;
        const auto from = place(at, mark % 3 == 0 ? 62.0F : 67.0F);
        const auto to   = place(at, 72.0F);
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, 1.6F, TickColor);
    }
    const auto hand = place(degrees, 91.0F);
    gfx::fillSmoothCircle(canvas, hand.x, hand.y, 18, LabelColor);
    gfx::fillSmoothCircle(canvas, hand.x, hand.y, 12, SurfaceColor);

    const int tenths        = static_cast<int>(std::lround(degrees * 10.0F));
    const std::string whole = std::to_string(tenths / 10);
    const std::string part  = "." + std::to_string(tenths % 10);
    canvas.setFont(&AngleFont);
    const int wide = canvas.textWidth(whole.c_str());
    canvas.setFont(&PartFont);
    const int all  = wide + canvas.textWidth(part.c_str()) + 14;
    const int left = Middle - all / 2;
    write(canvas, whole.c_str(), left, 166, AngleFont, LabelColor, BackgroundColor, lgfx::textdatum_t::middle_left);
    write(canvas, part.c_str(), left + wide, 178, PartFont, LabelColor, BackgroundColor,
          lgfx::textdatum_t::middle_left);
    gfx::fillSmoothCircle(canvas, left + all - 5, 146, 6, LabelColor);
    gfx::fillSmoothCircle(canvas, left + all - 5, 146, 3, BackgroundColor);
    write(canvas, "OK sets zero", Middle, 220, SmallFont, LabelColor, BackgroundColor);
}

}  // namespace view
