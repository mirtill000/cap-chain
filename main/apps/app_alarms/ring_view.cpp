/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ring_view.h"

#include "alarm_theme.h"
#include "note_sound.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/adpcm_clip.h>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/idle_timer.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/text_view/text_view.h>
#include <assets/assets.h>
#include <cmath>
#include <cstring>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int ScreenSize           = 240;
constexpr std::uint32_t FrameMs    = 33;
constexpr std::uint32_t DurationMs = 2 * 60 * 1000;
constexpr int MinimumVolume        = 40;
constexpr std::uint32_t GentleMs   = 60 * 1000;
// At the start of a gentle one.
constexpr int FirstVolume = 8;
constexpr int FirstLight  = 4;

const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};
// With the accents.
const lgfx::LVGLFont NoteFont{&font_noto_sans_semibold_18};
const lgfx::LVGLFont ValueFont{&font_noto_sans_semibold_32};
// Digits only.
const lgfx::LVGLFont ClockFont{&font_noto_sans_semibold_64};

std::unique_ptr<lgfx::LGFX_Sprite> createSprite()
{
    auto sprite = std::make_unique<lgfx::LGFX_Sprite>(&GetHAL().gfxCanvas());
    sprite->setColorDepth(GetHAL().gfxCanvas().getColorDepth());
    sprite->setPsram(true);
    if (sprite->createSprite(ScreenSize, ScreenSize) == nullptr) {
        return nullptr;
    }
    return sprite;
}

void copy(const lgfx::LGFX_Sprite& from, lgfx::LGFX_Sprite& to)
{
    std::memcpy(to.getBuffer(), from.getBuffer(), from.bufferLength());
}

void drawBell(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t color)
{
    gfx::fillSmoothCircle(canvas, x, y - 19, 4, color);
    gfx::fillSmoothRoundRect(canvas, x - 14, y - 17, 28, 36, 14, color);
    gfx::fillSmoothRoundRect(canvas, x - 20, y + 9, 40, 9, 4, color);
    gfx::fillSmoothCircle(canvas, x, y + 22, 5, color);
}

}  // namespace

namespace alarms {

RingView::RingView(std::string title, std::string subtitle, const Style& style, std::uint32_t now)
    : _style(style),
      _title(std::move(title)),
      _subtitle(std::move(subtitle)),
      _started_at(now),
      _drawn_at(now - FrameMs)
{
    // Without memory it only plays.
    _behind = createSprite();
    _canvas = _behind != nullptr ? createSprite() : nullptr;
    if (_canvas != nullptr) {
        copy(GetHAL().gfxCanvas(), *_behind);
    }
    // An endless sound would cover it.
    audio::pause_source(true);
    // For the voice notes. An app that wants another one sets it again.
    audio::use_sample_rate(audio::UsualSampleRate);
    // A key held for the app does not answer.
    screen_off::waitForRelease();
    auto& hal            = GetHAL();
    _usual_light         = screen_off::usualLight();
    _full_light          = std::max(hal.deviceSettings().backlightBrightness, _usual_light);
    const int now_volume = hal.getSpeakerVolume();
    _full_volume         = style.loud ? std::max(now_volume, MinimumVolume) : now_volume;
    if (style.gentle || _full_volume != now_volume) {
        _usual_volume = now_volume;
    }
    // Before the display wakes: it would be too bright for a moment.
    screen_off::fade(1.0F);
    screen_off::stayOn();
    setStrength(style.gentle ? 0.0F : 1.0F);
    if (style.stopWith != StopWith::Button) {
        _task.emplace(style.stopWith);
        _sensor.start();
    }
    if (style.note != NoNote) {
        readNote();
    }
    // After the volume: at zero it would not even try.
    _sound.start(now);
}

RingView::~RingView()
{
    _sound.stop();
    _worker.detach();
    if (_playing) {
        audio::stop_pcm();
    }
    if (_usual_volume) {
        GetHAL().setSpeakerVolume(*_usual_volume);
    }
    audio::pause_source(false);
    screen_off::endFade();
    GetHAL().setBackLightBrightness(_usual_light);
    if (_canvas != nullptr) {
        copy(*_behind, GetHAL().gfxCanvas());
        GetHAL().presentGfx();
    }
    // The answer is not for the app.
    screen_off::waitForRelease();
}

void RingView::setStrength(float time)
{
    auto& hal       = GetHAL();
    const int light = time >= 1.0F ? _full_light : screen_off::fadedBrightness(_full_light, FirstLight, 1.0F - time);
    if (light != hal.getBackLightBrightness()) {
        hal.setBackLightBrightness(light);
    }
    const int volume =
        time >= 1.0F ? _full_volume
                     : std::min(_full_volume,
                                FirstVolume + static_cast<int>(time * static_cast<float>(_full_volume - FirstVolume)));
    if (volume != hal.getSpeakerVolume()) {
        hal.setSpeakerVolume(volume);
    }
}

void RingView::readNote()
{
    auto samples = std::make_shared<std::vector<std::int16_t>>();
    _worker.post([samples, note = _style.note, block = _next_block]() { return loadNote(note, block, *samples); },
                 [this, samples](bool read) {
                     _read_all = !read;
                     _next_block += NoteBlocks;
                     _part = std::move(*samples);
                 });
}

bool RingView::feedNote()
{
    if (!_part.empty()) {
        audio::append_pcm(_part);
        _part.clear();
    }
    if (_read_all) {
        return audio::pcm_playing();
    }
    if (!_worker.busy() && audio::pcm_remaining() < NoteBlocks * audio::AdpcmBlockSamples) {
        readNote();
    }
    return true;
}

// False without the note: there is nothing to hear.
bool RingView::playNote()
{
    if (_read_all && _part.empty()) {
        return false;
    }
    _sound.stop();
    audio::stop_pcm();
    _playing = true;
    _title   = "Note " + std::to_string(_style.note + 1);
    return true;
}

RingView::Answer RingView::update(std::uint32_t now)
{
    screen_off::stayOn();
    screen_off::keepLight();
    if (_style.gentle) {
        setStrength(std::min(1.0F, static_cast<float>(now - _started_at) / static_cast<float>(GentleMs)));
    }
    if (_task) {
        if (_sensor.update()) {
            _task->step(_sensor.input().up(), _sensor.sample().acceleration, _sensor.seconds());
            if (_task->done()) {
                return Answer::Stop;
            }
        } else {
            _task.reset();
        }
    }
    _worker.poll();
    if (_playing && !feedNote()) {
        return Answer::Stop;
    }
    if (!_playing) {
        _sound.update(now);
    }
    switch (_key_manager.update()) {
        case input::KeyEvent::OkPressed:
        case input::KeyEvent::Home:
            if (!_task && !(_style.note != NoNote && !_playing && playNote())) {
                return Answer::Stop;
            }
            break;
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            return Answer::Later;
        default:
            break;
    }
    if (!_playing && now - _started_at >= DurationMs + (_style.gentle ? GentleMs : 0)) {
        return Answer::Ignored;
    }
    if (_canvas != nullptr && now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        draw(now - _started_at);
        copy(*_canvas, GetHAL().gfxCanvas());
        GetHAL().presentGfx();
    }
    return Answer::None;
}

void RingView::draw(std::uint32_t elapsed)
{
    auto& canvas = *_canvas;
    canvas.fillScreen(Theme.background);
    const float seconds = static_cast<float>(elapsed) / 1000.0F;
    // A wave leaves the bell each second.
    const float wave = seconds - std::floor(seconds);
    const int radius = 34 + static_cast<int>(wave * 16.0F);
    gfx::fillSmoothCircle(canvas, 120, 66, radius, Theme.track);
    gfx::fillSmoothCircle(canvas, 120, 66, 36, Theme.accent);
    drawBell(canvas, 120 + static_cast<int>(std::lround(std::sin(seconds * 40.0F) * 2.5F)), 65, 0xFFFFFF);

    const auto text = [&canvas](const lgfx::LVGLFont& font, std::uint32_t color, const std::string& value, int y) {
        canvas.setFont(&font);
        canvas.setTextColor(color);
        canvas.drawString(value.c_str(), ScreenSize / 2, y);
    };
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
    const bool digits = _title.find_first_not_of("0123456789:") == std::string::npos;
    text(digits ? ClockFont : ValueFont, Theme.text, _title, _task ? 130 : 136);
    if (_task) {
        constexpr int Width = 160;
        text(TitleFont, Theme.text, _task->hint(), 177);
        gfx::fillSmoothRoundRect(canvas, 120 - Width / 2, 195, Width, 10, 5, Theme.track);
        if (const int filled = static_cast<int>(_task->progress() * Width); filled > 0) {
            gfx::fillSmoothRoundRect(canvas, 120 - Width / 2, 195, std::max(filled, 10), 10, 5, Theme.accent);
        }
    } else if (_style.text) {
        const auto lines = ::view::wrapText(canvas, &NoteFont, _subtitle, ScreenSize - 24);
        const int count  = std::min(static_cast<int>(lines.size()), 2);
        for (int line = 0; line < count; ++line) {
            text(NoteFont, Theme.text, lines[static_cast<std::size_t>(line)], (count == 1 ? 184 : 175) + line * 22);
        }
        text(TextFont, Theme.secondary, "OK to stop, arrows for later", 222);
        return;
    } else {
        text(TitleFont, Theme.secondary, _subtitle, 178);
        text(TextFont, Theme.text, _style.note != NoNote && !_playing ? "OK to listen" : "OK to stop", 204);
    }
    text(TextFont, Theme.secondary, "Arrows for 5 more minutes", 224);
}

}  // namespace alarms
