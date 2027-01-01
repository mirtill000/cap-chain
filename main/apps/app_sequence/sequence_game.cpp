/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sequence_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>

namespace {

// In steps of 10 ms.
constexpr int FirstPause  = 70;
constexpr int SlowestShow = 42;
constexpr int FastestShow = 18;
constexpr int Gap         = 12;
constexpr int PressedFor  = 20;
constexpr int WrongFor    = 90;

constexpr int PadY      = 74;
constexpr int PadWidth  = 66;
constexpr int PadHeight = 104;
constexpr int PadGap    = 9;
constexpr int PadX      = (240 - sequence::Pads * PadWidth - (sequence::Pads - 1) * PadGap) / 2;

constexpr std::uint32_t DimColors[sequence::Pads] = {0xF6CDC6, 0xF9E5B5, 0xC5E3EF};
constexpr std::uint32_t LitColors[sequence::Pads] = {0xEC6F5F, 0xF4B731, 0x3FA4CB};
constexpr const char* Labels[sequence::Pads]      = {"PREV", "OK", "NEXT"};
constexpr int Tones[sequence::Pads]               = {392, 523, 659};
constexpr int WrongTone                           = 150;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TextFont{&font_noto_sans_semibold_20};

}  // namespace

namespace sequence {

void SequenceGame::start()
{
    _lights.clear();
    _score = 0;
    _over  = false;
    nextRound();
}

void SequenceGame::nextRound()
{
    _lights.push_back(static_cast<std::uint8_t>(game::random(Pads)));
    _phase    = Phase::Show;
    _position = 0;
    _lit      = -1;
    _wait     = FirstPause;
    _redraw   = true;
}

void SequenceGame::light(int pad, int steps)
{
    _lit     = pad;
    _lit_for = steps;
    _redraw  = true;
    audio::play_tone(Tones[pad], static_cast<float>(steps) * game::StepSeconds);
}

bool SequenceGame::input(input::KeyEvent event)
{
    int pad = -1;
    if (event == input::KeyEvent::Previous) {
        pad = 0;
    } else if (event == input::KeyEvent::OkPressed) {
        pad = 1;
    } else if (event == input::KeyEvent::Next) {
        pad = 2;
    }
    // Buttons pressed while the lights are shown do nothing.
    if (pad < 0 || _phase != Phase::Repeat || _position >= _lights.size()) {
        return true;
    }
    if (pad != _lights[_position]) {
        _phase   = Phase::Wrong;
        _lit     = _lights[_position];
        _lit_for = WrongFor;
        _redraw  = true;
        audio::play_tone(WrongTone, 0.4F);
        return true;
    }
    light(pad, PressedFor);
    if (++_position == _lights.size()) {
        ++_score;
    }
    return true;
}

void SequenceGame::step()
{
    if (_lit >= 0) {
        if (--_lit_for > 0) {
            return;
        }
        _lit    = -1;
        _wait   = Gap;
        _redraw = true;
        if (_phase == Phase::Wrong) {
            _over = true;
        } else if (_phase == Phase::Repeat && _position == _lights.size()) {
            nextRound();
        }
        return;
    }
    if (_phase != Phase::Show || --_wait > 0) {
        return;
    }
    if (_position < _lights.size()) {
        light(_lights[_position++], std::max(FastestShow, SlowestShow - 2 * static_cast<int>(_lights.size())));
    } else {
        _phase    = Phase::Repeat;
        _position = 0;
        _redraw   = true;
    }
}

void SequenceGame::draw(lgfx::LGFX_Sprite& canvas, float)
{
    _redraw = false;
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setFont(&SmallFont);
    for (int pad = 0; pad < Pads; ++pad) {
        const int x      = PadX + pad * (PadWidth + PadGap);
        const bool lit   = pad == _lit;
        const int grow   = lit ? 4 : 0;
        const auto color = lit ? LitColors[pad] : DimColors[pad];
        gfx::fillSmoothRoundRect(canvas, x - grow, PadY - grow, PadWidth + grow * 2, PadHeight + grow * 2, 18 + grow,
                                 color);
        canvas.setBaseColor(color);
        canvas.setTextColor(lit ? 0xFFFFFFU : Theme.text);
        canvas.drawString(Labels[pad], x + PadWidth / 2, PadY + PadHeight / 2);
    }
    canvas.setFont(&TextFont);
    canvas.setBaseColor(Theme.background);
    canvas.setTextColor(Theme.text);
    const char* text = _phase == Phase::Show ? "Watch" : (_phase == Phase::Repeat ? "Your turn" : "It was this");
    canvas.drawString(text, 120, 208);
}

}  // namespace sequence
