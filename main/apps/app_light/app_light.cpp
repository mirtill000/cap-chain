/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_light.h"

#include "sos.h"

#include <M5GFX.h>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <array>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>

using motion_game::write;

namespace {

constexpr int Middle                    = 120;
constexpr std::uint32_t BackgroundColor = 0xFFF0B8;
constexpr std::uint32_t LabelMs         = 2500;

struct LightColor {
    const char* name;
    std::uint32_t screen;
    std::uint32_t text;
    // The LED needs other values to look the same.
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
};

constexpr std::array<LightColor, 7> Colors = {{
    {"White", 0xFFFFFF, 0x8C93A6, 255, 255, 255},
    {"Warm", 0xFFD9A0, 0x9A6A2C, 255, 140, 40},
    {"Red", 0xFF2A1F, 0xFFC4BE, 255, 0, 0},
    {"Orange", 0xFF9A2E, 0x8A4A05, 255, 70, 0},
    {"Green", 0x3BE070, 0x0F6A30, 0, 255, 0},
    {"Blue", 0x3F7BFF, 0xCFDDFF, 0, 0, 255},
    {"Pink", 0xFF7FC0, 0x8A2559, 255, 20, 90},
}};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_32};

}  // namespace

AppLight::AppLight() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Light";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_light);
    app_info.userData = &_theme_color;
}

void AppLight::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppLight::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    // The display is as bright as it can be, only here.
    screen_off::stayOn();
    _brightness = GetHAL().getBackLightBrightness();
    GetHAL().setBackLightBrightness(100);
    _sos        = false;
    _lit        = true;
    _dirty      = true;
    _touched_at = GetHAL().millis();
}

void AppLight::onRunning()
{
    screen_off::stayOn();
    screen_off::keepLight();
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        _color = (_color + (event == input::KeyEvent::Next ? 1 : Colors.size() - 1)) % Colors.size();
        _dirty = true;
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        _sos       = !_sos;
        _sos_since = now;
        _dirty     = true;
    }
    if (_dirty) {
        _touched_at = now;
    }
    const bool lit   = !_sos || light::sosLit(now - _sos_since);
    const bool label = now - _touched_at < LabelMs;
    if (_dirty || lit != _lit || label != _label) {
        _dirty = false;
        _lit   = lit;
        _label = label;
        show(now);
    }
}

void AppLight::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    GetHAL().setRgbColor(0, 0, 0);
    if (_brightness > 0) {
        GetHAL().setBackLightBrightness(_brightness);
    }
}

void AppLight::show(std::uint32_t)
{
    const auto& color     = Colors[_color];
    const auto background = _lit ? color.screen : 0x000000U;
    auto& canvas          = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    canvas.fillScreen(background);
    if (_label) {
        const auto text = _lit ? color.text : 0x606060U;
        write(canvas, _sos ? "SOS" : color.name, Middle, 104, TitleFont, text, background);
        write(canvas, _sos ? "OK for a steady light" : "OK for SOS", Middle, 142, SmallFont, text, background);
    }
    GetHAL().presentGfx();
    if (!GetHAL().setRgbColor(_lit ? color.red : 0, _lit ? color.green : 0, _lit ? color.blue : 0)) {
        mclog::tagWarn(getAppInfo().name, "the LED does not answer");
    }
}
