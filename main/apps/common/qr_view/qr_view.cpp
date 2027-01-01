/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "qr_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <array>
#include <assets/assets.h>
#include <cstdint>
#include <hal/hal.h>

namespace {

constexpr int CenterX = 120;
// The card leaves a white border of at least four modules around the code.
constexpr int CardY    = 10;
constexpr int CardSize = 184;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

}  // namespace

namespace view {

int qrVersion(std::size_t size)
{
    // Bytes of data with error correction L. Larger codes are too dense for the display.
    constexpr std::array<std::size_t, 10> Capacities = {17, 32, 53, 78, 106, 134, 154, 192, 230, 271};
    for (std::size_t index = 0; index < Capacities.size(); ++index) {
        if (size <= Capacities[index]) {
            return static_cast<int>(index) + 1;
        }
    }
    return 0;
}

void drawQrPage(const ListTheme& theme, const std::string& text, const std::string& title, const std::string& hint)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(theme.background);
    canvas.setTextColor(theme.text);

    const int version = text.empty() ? 0 : qrVersion(text.size());
    if (version == 0) {
        canvas.setFont(&TitleFont);
        canvas.drawString(title.c_str(), CenterX, 104);
        canvas.setFont(&TextFont);
        canvas.setTextColor(theme.secondary);
        canvas.drawString(hint.c_str(), CenterX, 138);
    } else {
        gfx::fillSmoothRoundRect(canvas, CenterX - CardSize / 2, CardY, CardSize, CardSize, 14, 0xFFFFFF);
        // Whole pixels for each module, with four free modules on each side.
        const int modules = version * 4 + 17;
        const int scale   = CardSize / (modules + 8);
        const int size    = modules * scale;
        canvas.qrcode(text.c_str(), CenterX - size / 2, CardY + (CardSize - size) / 2, size,
                      static_cast<std::uint8_t>(version));
        const bool two_lines = !hint.empty();
        canvas.setFont(&TextFont);
        canvas.drawString(fitText(canvas, &TextFont, title, 216).c_str(), CenterX, two_lines ? 206 : 208);
        canvas.setFont(&SmallFont);
        canvas.setTextColor(theme.secondary);
        canvas.drawString(hint.c_str(), CenterX, 226);
    }
}

}  // namespace view
