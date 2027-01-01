/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "weather_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

namespace {

constexpr int CenterX = 120;

constexpr std::uint32_t SunColor   = 0xFFC64D;
constexpr std::uint32_t MoonColor  = 0x8CA0E8;
constexpr std::uint32_t CloudColor = 0x9CB6CC;
constexpr std::uint32_t RainColor  = 0x4A9BD9;
constexpr std::uint32_t SnowColor  = 0x74B8E8;
constexpr std::uint32_t BoltColor  = 0xF2A93B;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_64};

constexpr const char* Weekdays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

// Drawn around a center; the size is the width of the picture.
class SkyPainter {
public:
    SkyPainter(lgfx::LGFX_Sprite& canvas, int x, int y, int size, std::uint32_t background)
        : _canvas(canvas), _x(x), _y(y), _size(static_cast<float>(size)), _background(background)
    {
    }

    void draw(weather::Sky sky, bool night)
    {
        using weather::Sky;
        switch (sky) {
            case Sky::Clear:
                night ? moon(0.0F, 0.0F, 0.34F) : sun(0.0F, 0.0F, 0.25F);
                break;
            case Sky::PartlyCloudy:
                night ? moon(0.18F, -0.16F, 0.24F) : sun(0.16F, -0.14F, 0.19F);
                cloud(-0.06F, 0.14F, 0.78F);
                break;
            case Sky::Cloudy:
                cloud(0.0F, 0.0F, 1.0F);
                break;
            case Sky::Fog:
                cloud(0.0F, -0.14F, 0.86F);
                line(-0.36F, 0.24F, 0.36F, 0.24F, 0.035F, CloudColor);
                line(-0.24F, 0.38F, 0.26F, 0.38F, 0.035F, CloudColor);
                break;
            case Sky::Drizzle:
                cloud(0.0F, -0.12F, 0.9F);
                line(-0.12F, 0.28F, -0.15F, 0.36F, 0.035F, RainColor);
                line(0.12F, 0.28F, 0.09F, 0.36F, 0.035F, RainColor);
                break;
            case Sky::Rain:
                cloud(0.0F, -0.12F, 0.9F);
                for (const float x : {-0.22F, 0.0F, 0.22F}) {
                    line(x + 0.03F, 0.24F, x - 0.04F, 0.42F, 0.035F, RainColor);
                }
                break;
            case Sky::Snow:
                cloud(0.0F, -0.12F, 0.9F);
                circle(-0.22F, 0.28F, 0.05F, SnowColor);
                circle(0.0F, 0.38F, 0.05F, SnowColor);
                circle(0.22F, 0.28F, 0.05F, SnowColor);
                break;
            case Sky::Storm:
                cloud(0.0F, -0.12F, 0.9F);
                line(0.07F, 0.16F, -0.07F, 0.31F, 0.04F, BoltColor);
                line(-0.07F, 0.31F, 0.08F, 0.31F, 0.04F, BoltColor);
                line(0.08F, 0.31F, -0.06F, 0.46F, 0.04F, BoltColor);
                break;
        }
    }

private:
    int across(float x) const
    {
        return _x + static_cast<int>(std::lround(x * _size));
    }

    int down(float y) const
    {
        return _y + static_cast<int>(std::lround(y * _size));
    }

    int length(float value) const
    {
        return std::max(1, static_cast<int>(std::lround(value * _size)));
    }

    void circle(float x, float y, float radius, std::uint32_t color)
    {
        gfx::fillSmoothCircle(_canvas, across(x), down(y), length(radius), color);
    }

    void line(float x1, float y1, float x2, float y2, float half, std::uint32_t color)
    {
        gfx::drawWideLine(_canvas, across(x1), down(y1), across(x2), down(y2), std::max(1.0F, half * _size), color);
    }

    void sun(float x, float y, float radius)
    {
        for (int ray = 0; ray < 8; ++ray) {
            const float angle = static_cast<float>(ray) * 0.7853982F;
            const float dx    = std::cos(angle);
            const float dy    = std::sin(angle);
            line(x + dx * radius * 1.42F, y + dy * radius * 1.42F, x + dx * radius * 1.78F, y + dy * radius * 1.78F,
                 radius * 0.16F, SunColor);
        }
        circle(x, y, radius, SunColor);
    }

    void moon(float x, float y, float radius)
    {
        circle(x, y, radius, MoonColor);
        circle(x + radius * 0.45F, y - radius * 0.3F, radius * 0.85F, _background);
    }

    void cloud(float x, float y, float scale)
    {
        // The outline keeps the cloud apart from the sun behind it.
        for (const bool outline : {true, false}) {
            const std::uint32_t color = outline ? _background : CloudColor;
            const float extra         = outline ? 0.05F : 0.0F;
            circle(x - 0.24F * scale, y + 0.06F * scale, 0.17F * scale + extra, color);
            circle(x - 0.02F * scale, y - 0.08F * scale, 0.24F * scale + extra, color);
            circle(x + 0.25F * scale, y + 0.05F * scale, 0.18F * scale + extra, color);
            const int left   = across(x - 0.24F * scale);
            const int top    = down(y - extra);
            const int right  = across(x + 0.25F * scale);
            const int bottom = down(y + 0.23F * scale + extra);
            _canvas.fillRect(left, top, right - left, bottom - top + 1, color);
        }
    }

    lgfx::LGFX_Sprite& _canvas;
    int _x;
    int _y;
    float _size;
    std::uint32_t _background;
};

}  // namespace

namespace weather {

void drawSky(lgfx::LGFX_Sprite& canvas, int x, int y, int size, std::uint32_t background, Sky sky, bool night)
{
    SkyPainter(canvas, x, y, size, background).draw(sky, night);
}

void draw(const Content& content)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    const auto text = [&canvas](const lgfx::LVGLFont& font, std::uint32_t color, const std::string& value, int x, int y,
                                int width) {
        canvas.setFont(&font);
        canvas.setTextColor(color);
        canvas.drawString(::view::fitText(canvas, &font, value, width).c_str(), x, y);
    };

    text(TitleFont, Theme.text, content.place, CenterX, 20, 212);
    if (!content.forecast) {
        text(TitleFont, Theme.text, content.message, CenterX, 116, 220);
        text(TextFont, Theme.secondary, content.hint, CenterX, 148, 220);
        GetHAL().presentGfx();
        return;
    }

    const auto& forecast = *content.forecast;
    text(SmallFont, Theme.secondary, content.status, CenterX, 41, 220);
    SkyPainter(canvas, 62, 92, 84, Theme.background).draw(forecast.sky, forecast.night);
    canvas.setFont(&LargeFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString((std::to_string(forecast.temperature) + "\xC2\xB0").c_str(), 168, 90);
    text(TextFont, Theme.text,
         std::string(skyName(forecast.sky, forecast.night)) + ", " + std::to_string(forecast.wind) + " km/h", CenterX,
         143, 220);

    constexpr int CardWidth = 68;
    for (std::size_t index = 0; index < forecast.days.size(); ++index) {
        const auto& day  = forecast.days[index];
        const int x      = 11 + static_cast<int>(index) * (CardWidth + 7);
        const int center = x + CardWidth / 2;
        gfx::fillSmoothRoundRect(canvas, x, 160, CardWidth, 72, 14, Theme.surface);
        canvas.setBaseColor(Theme.surface);
        text(SmallFont, Theme.secondary, index == 0 ? "Today" : Weekdays[day.weekday], center, 171, CardWidth);
        SkyPainter(canvas, center, 194, 30, Theme.surface).draw(day.sky, false);
        text(SmallFont, Theme.text, std::to_string(day.maximum) + " / " + std::to_string(day.minimum), center, 220,
             CardWidth);
    }
    GetHAL().presentGfx();
}

}  // namespace weather
