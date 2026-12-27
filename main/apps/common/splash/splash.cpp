/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "splash.h"

#include <apps/common/gfx/image.h>
#include <assets/assets.h>
#include <cmath>

namespace splash {

namespace {

constexpr int ScreenSize           = 240;
constexpr std::uint32_t Sky        = 0xCBDEEE;
constexpr std::uint32_t VersionInk = 0xCBDEEE;

struct Wave {
    int y;
    float height;
    // Radians for each pixel and for each second.
    float length;
    float speed;
    std::uint32_t color;
};

constexpr Wave Behind = {154, 5.0F, 0.045F, 1.6F, 0xA9BEDA};
constexpr Wave Middle = {166, 5.0F, 0.038F, -2.0F, 0x899BB9};
constexpr Wave Front  = {178, 5.0F, 0.032F, 2.4F, PanelColor};

float heightOf(const Wave& wave, float x, float seconds)
{
    return static_cast<float>(wave.y) + wave.height * std::sin(x * wave.length + seconds * wave.speed);
}

void drawWave(lgfx::LGFX_Sprite& canvas, const Wave& wave, float seconds)
{
    for (int x = 0; x < ScreenSize; ++x) {
        const int top = static_cast<int>(std::lround(heightOf(wave, static_cast<float>(x), seconds)));
        canvas.drawFastVLine(x, top, ScreenSize - top, wave.color);
    }
}

}  // namespace

void draw(lgfx::LGFX_Sprite& canvas, float seconds, const std::string& version, bool named)
{
    const auto& captain = image_boot_captain;
    canvas.fillScreen(Sky);
    // The background of the picture is the sky: all the waves go in front.
    const int left = (ScreenSize - captain.width) / 2;
    const int top  = static_cast<int>(std::lround(heightOf(Middle, ScreenSize / 2.0F, seconds))) - 130;
    gfx::drawImage(canvas, captain, left, top);
    drawWave(canvas, Behind, seconds);
    drawWave(canvas, Middle, seconds);
    drawWave(canvas, Front, seconds);
    if (!named) {
        return;
    }

    const lgfx::LVGLFont name_font{&font_noto_sans_semibold_32};
    const lgfx::LVGLFont version_font{&font_noto_sans_semibold_14};
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(PanelColor);
    canvas.setTextColor(PanelText);
    canvas.setFont(&name_font);
    canvas.drawString("Capitano", ScreenSize / 2, 203);
    canvas.setTextColor(VersionInk);
    canvas.setFont(&version_font);
    canvas.drawString(version.c_str(), ScreenSize / 2, 227);
}

}  // namespace splash
