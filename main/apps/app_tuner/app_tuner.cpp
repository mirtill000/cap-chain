/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_tuner.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string>

using motion_game::write;
using tuner::Instruments;

namespace {

constexpr int Middle                    = 120;
constexpr std::uint32_t FrameMs         = 50;
constexpr std::uint32_t ForgetMs        = 1500;
constexpr float TunedCents              = 5.0F;
constexpr float GaugeCents              = 50.0F;
constexpr std::uint32_t BackgroundColor = 0xF9D3C0;
constexpr std::uint32_t TunedColor      = 0xB5E8BC;
constexpr std::uint32_t SurfaceColor    = 0xFFF8F3;
constexpr std::uint32_t TextColor       = 0x7E3F27;
constexpr std::uint32_t TunedText       = 0x1F6A35;
constexpr std::uint32_t NeedleColor     = 0xE0714C;
constexpr std::uint32_t TunedNeedle     = 0x3FAF5F;
constexpr std::array<int, 4> Tunings    = {440, 441, 442, 432};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont MarkFont{&font_noto_sans_semibold_32};
const lgfx::LVGLFont NoteFont{&font_noto_sans_semibold_64};

}  // namespace

AppTuner::AppTuner() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Tuner";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_tuner);
    app_info.userData = &_theme_color;
}

void AppTuner::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppTuner::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _samples.resize(tuner::WindowSize);
    _finder      = std::make_unique<tuner::PitchFinder>(GetHAL().getAudioSampleRate());
    _found_count = 0;
    _needle      = 0.0F;
    _listened_at = 0;
    _note.reset();
    _failed = !GetHAL().startSoundMeter();
}

void AppTuner::onRunning()
{
    screen_off::stayOn();
    // The speaker is off: an alarm closes the app to ring.
    alarms::service().hold();
    const std::uint32_t now = GetHAL().millis();
    const auto event        = _key_manager.update();
    if (event == input::KeyEvent::Home || alarms::service().waiting()) {
        // The speaker is off until the microphone is.
        GetHAL().stopSoundMeter();
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        _kind = (_kind + (event == input::KeyEvent::Next ? 1 : Instruments.size() - 1)) % Instruments.size();
    } else if (event == input::KeyEvent::OkPressed) {
        _tuning = (_tuning + 1) % Tunings.size();
    }
    if (now - _listened_at < FrameMs) {
        return;
    }
    _listened_at = now;
    listen(now);
    draw();
    GetHAL().presentGfx();
}

void AppTuner::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close, slowest search {} ms", _slowest);
    GetHAL().stopSoundMeter();
    _finder.reset();
    std::vector<std::int16_t>().swap(_samples);
}

void AppTuner::listen(std::uint32_t now)
{
    if (_failed || !GetHAL().recentSound(_samples.data(), _samples.size())) {
        return;
    }
    const std::uint32_t started = GetHAL().millis();
    const auto hertz            = _finder->find(_samples.data());
    _slowest                    = std::max(_slowest, GetHAL().millis() - started);
    if (!hertz) {
        if (now - _heard_at >= ForgetMs) {
            _note.reset();
            _found_count = 0;
        }
        return;
    }
    // Another string: the old values do not count.
    if (_found_count > 0 && std::abs(std::log2(*hertz / _hertz)) > 0.04F && now - _heard_at > 120) {
        _found_count = 0;
    }
    _heard_at                              = now;
    _found[_found_count++ % _found.size()] = *hertz;
    auto sorted                            = _found;
    const auto count                       = std::min(_found_count, _found.size());
    std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(count));
    _hertz = sorted[count / 2];

    const auto a4          = static_cast<float>(Tunings[_tuning]);
    const auto& instrument = Instruments[_kind];
    tuner::Note note       = tuner::nearestNote(_hertz, a4);
    if (instrument.strings > 0) {
        _string = tuner::nearestString(instrument, _hertz, a4, note);
    }
    const float cents = std::clamp(note.cents, -GaugeCents, GaugeCents);
    _needle           = _note && _note->midi == note.midi ? _needle + (cents - _needle) * 0.4F : cents;
    _note             = note;
}

void AppTuner::drawGauge(lgfx::LGFX_Sprite& canvas, std::uint32_t background, bool tuned) const
{
    constexpr int CenterY   = 132;
    constexpr float Degrees = 62.0F;
    const auto text         = tuned ? TunedText : TextColor;
    for (int mark = -5; mark <= 5; ++mark) {
        const float angle = static_cast<float>(mark) / 5.0F * Degrees;
        const auto from   = motion_game::around(angle, mark == 0 ? 90.0F : 98.0F, Middle, CenterY);
        const auto to     = motion_game::around(angle, 106.0F, Middle, CenterY);
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, mark == 0 ? 3.0F : 1.8F, text);
    }
    if (_note) {
        const auto place = motion_game::around(_needle / GaugeCents * Degrees, 98.0F, Middle, CenterY);
        gfx::fillSmoothCircle(canvas, place.x, place.y, 13, background);
        gfx::fillSmoothCircle(canvas, place.x, place.y, 10, tuned ? TunedNeedle : NeedleColor);
    }
}

void AppTuner::drawStrings(lgfx::LGFX_Sprite& canvas, std::uint32_t background) const
{
    const auto& instrument = Instruments[_kind];
    const auto count       = static_cast<int>(instrument.strings);
    const bool tuned       = background == TunedColor;
    for (int index = 0; index < count; ++index) {
        const int x       = Middle + (2 * index - count + 1) * 17;
        const bool active = _note && static_cast<std::size_t>(index) == _string;
        const auto color  = active ? (tuned ? TunedNeedle : NeedleColor) : SurfaceColor;
        gfx::fillSmoothCircle(canvas, x, 189, 15, color);
        write(canvas, tuner::nameOf(instrument.notes[static_cast<std::size_t>(index)]), x, 189, SmallFont,
              active ? SurfaceColor : TextColor, color);
    }
}

void AppTuner::draw()
{
    auto& canvas          = GetHAL().gfxCanvas();
    const bool tuned      = _note && std::abs(_note->cents) <= TunedCents;
    const auto background = tuned ? TunedColor : BackgroundColor;
    const auto text       = tuned ? TunedText : TextColor;
    canvas.setTextSize(1);
    canvas.fillScreen(background);
    drawGauge(canvas, background, tuned);
    if (_failed) {
        write(canvas, "No microphone", Middle, 118, TextFont, text, background);
    } else if (!_note) {
        write(canvas, "Play a note", Middle, 118, TextFont, text, background);
    } else {
        const std::string name = tuner::nameOf(_note->midi);
        const bool sharp       = name.size() > 1;
        write(canvas, name.substr(0, 1).c_str(), Middle, 98, NoteFont, text, background);
        write(canvas, sharp ? "#" : "", Middle + 36, 82, MarkFont, text, background);
        write(canvas, std::to_string(tuner::octaveOf(_note->midi)).c_str(), Middle + 36, 116, TextFont, text,
              background);
        const int cents = static_cast<int>(std::lround(_note->cents));
        const char* way = std::abs(cents) > 99 ? (cents < 0 ? "Much too low" : "Much too high")
                                               : (cents < 0 ? "Too low" : "Too high");
        char line[32]   = {};
        std::snprintf(line, sizeof(line), "%.1f Hz", static_cast<double>(_hertz));
        write(canvas, tuned ? "In tune" : way, Middle, 144, TextFont, text, background);
        if (Instruments[_kind].strings == 0) {
            write(canvas, line, Middle, 189, TextFont, text, background);
        }
    }
    drawStrings(canvas, background);
    const std::string footer = std::string(Instruments[_kind].name) + "  A " + std::to_string(Tunings[_tuning]);
    write(canvas, footer.c_str(), Middle, 224, SmallFont, text, background);
}
