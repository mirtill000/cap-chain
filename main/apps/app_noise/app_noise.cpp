/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_noise.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <mooncake_log.h>
#include <string>

using noise::Theme;

namespace {

constexpr std::uint32_t FrameMs     = 50;
constexpr std::uint32_t SampleMs    = 200;
constexpr std::uint32_t ReferenceMs = 1000;
constexpr std::uint32_t LongestMs   = 5000;
constexpr std::size_t SampleCount   = 150;

constexpr int CardX       = 11;
constexpr int CardY       = 124;
constexpr int CardWidth   = 218;
constexpr int CardHeight  = 105;
constexpr int GraphX      = 21;
constexpr int GraphWidth  = 198;
constexpr int GraphTop    = 134;
constexpr int GraphHeight = 66;
// Shown below and above the reference.
constexpr float LowestDb  = -20.0F;
constexpr float HighestDb = 45.0F;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};

std::string signedText(float value)
{
    const int rounded = static_cast<int>(std::lround(value));
    return (rounded > 0 ? "+" : "") + std::to_string(rounded) + " dB";
}

int graphY(float difference)
{
    const float level = (std::clamp(difference, LowestDb, HighestDb) - LowestDb) / (HighestDb - LowestDb);
    return GraphTop + GraphHeight - static_cast<int>(std::lround(level * GraphHeight));
}

}  // namespace

AppNoise::AppNoise()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Noise";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_noise);
    app_info.userData = &_theme_color;
}

void AppNoise::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppNoise::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }

    _key_manager = {};
    _samples.clear();
    _samples.reserve(SampleCount);
    start(GetHAL().millis());
}

void AppNoise::onRunning()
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
    if (event == input::KeyEvent::OkPressed) {
        _state == State::Failed ? start(now) : setReference(now);
    }
    if (now - _drawn_at < FrameMs) {
        return;
    }
    _drawn_at = now;
    sample(now);
    draw(now);
    GetHAL().presentGfx();
}

void AppNoise::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    GetHAL().stopSoundMeter();
    std::vector<float>().swap(_samples);
}

void AppNoise::start(std::uint32_t now)
{
    _started_at = now;
    _drawn_at   = now - FrameMs;
    if (!GetHAL().startSoundMeter()) {
        _state = State::Failed;
        return;
    }
    setReference(now);
}

void AppNoise::setReference(std::uint32_t now)
{
    _state        = State::Settling;
    _reference_at = now;
    _sum          = 0.0F;
    _sum_count    = 0;
}

void AppNoise::sample(std::uint32_t now)
{
    if (_state == State::Failed) {
        return;
    }
    if (!GetHAL().soundLevel(_level)) {
        // It starts late, or stopped with an error.
        _reference_at = _state == State::Settling ? now : _reference_at;
        if (_state == State::Measuring || now - _started_at >= LongestMs) {
            GetHAL().stopSoundMeter();
            _state = State::Failed;
        }
        return;
    }
    if (_state == State::Settling) {
        _sum += _level;
        ++_sum_count;
        if (now - _reference_at >= ReferenceMs) {
            _reference = _sum / static_cast<float>(_sum_count);
            _state     = State::Measuring;
            _samples.clear();
        }
        return;
    }
    if (_samples.empty() || now - _sampled_at >= SampleMs) {
        _sampled_at = now;
        if (_samples.size() == SampleCount) {
            _samples.erase(_samples.begin());
        }
        _samples.push_back(_level - _reference);
    }
}

void AppNoise::draw(std::uint32_t now) const
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    canvas.setTextColor(Theme.text);
    if (_state != State::Measuring) {
        const bool failed = _state == State::Failed;
        canvas.setFont(&TitleFont);
        canvas.drawString(failed ? "Microphone not available" : "Listening...", 120, 104);
        canvas.setFont(&TextFont);
        canvas.setTextColor(Theme.secondary);
        canvas.drawString(failed ? "OK to retry" : "This will be 0 dB", 120, 138);
        return;
    }

    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString("Compared with before", 120, 22);
    ::view::drawBusyDot(canvas, 224, 24, now, Theme.accent, Theme.background);
    canvas.setFont(&ValueFont);
    canvas.setTextColor(Theme.text);
    canvas.drawString(signedText(_level - _reference).c_str(), 120, 61);
    canvas.setFont(&TextFont);
    canvas.setTextColor(Theme.secondary);
    canvas.drawString("OK sets 0 dB here", 120, 99);

    gfx::fillSmoothRoundRect(canvas, CardX, CardY, CardWidth, CardHeight, 16, Theme.surface);
    canvas.fillRect(GraphX, graphY(0.0F), GraphWidth, 2, Theme.track);
    // The newest value is on the right.
    const int count = static_cast<int>(_samples.size());
    int last_x      = GraphX + GraphWidth;
    int last_y      = graphY(0.0F);
    for (int index = 0; index < count; ++index) {
        const int x = GraphX + GraphWidth - (count - 1 - index) * GraphWidth / (static_cast<int>(SampleCount) - 1);
        const int y = graphY(_samples[static_cast<std::size_t>(index)]);
        if (index > 0) {
            gfx::drawWideLine(canvas, last_x, last_y, x, y, 2, Theme.accent);
        }
        last_x = x;
        last_y = y;
    }
    gfx::fillSmoothCircle(canvas, std::min(last_x, GraphX + GraphWidth - 4), last_y, 5, Theme.text);

    const float highest = count > 0 ? *std::max_element(_samples.begin(), _samples.end()) : 0.0F;
    canvas.setBaseColor(Theme.surface);
    canvas.setFont(&SmallFont);
    canvas.setTextColor(Theme.secondary);
    canvas.setTextDatum(lgfx::textdatum_t::middle_left);
    canvas.drawString("30 seconds", CardX + 14, 215);
    canvas.setTextDatum(lgfx::textdatum_t::middle_right);
    canvas.drawString(("Highest " + signedText(highest)).c_str(), CardX + CardWidth - 14, 215);
}
