/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "reflex_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <assets/assets.h>
#include <hal/hal.h>
#include <numeric>

namespace {

// In steps of 10 ms.
constexpr int ShortestWait          = 120;
constexpr int LongestWait           = 400;
constexpr int ResultSteps           = 100;
constexpr int SlowestReaction       = 200;
constexpr std::uint32_t GoColor     = 0xBDE8C0;
constexpr std::uint32_t GoTextColor = 0x2F6B3A;
constexpr std::uint32_t DotColor    = 0xF6BEB1;

const lgfx::LVGLFont HintFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};

}  // namespace

namespace reflex {

void ReflexGame::start()
{
    _times.fill(0);
    _round = 0;
    _over  = false;
    enter(Phase::Wait, ShortestWait + static_cast<int>(game::random(LongestWait - ShortestWait)));
}

void ReflexGame::enter(Phase phase, int steps)
{
    _phase      = phase;
    _steps_left = steps;
    _timing     = false;
    _redraw     = true;
}

bool ReflexGame::input(input::KeyEvent event)
{
    if (event != input::KeyEvent::OkPressed) {
        return false;
    }
    if (_phase == Phase::Go && _timing) {
        _times[_round] = std::min(static_cast<int>(GetHAL().millis() - _shown_at), SlowestReaction * 10);
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        enter(Phase::Result, ResultSteps);
    } else if (_phase == Phase::Wait) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        enter(Phase::TooSoon, ResultSteps);
    }
    return true;
}

void ReflexGame::step()
{
    if (--_steps_left > 0) {
        return;
    }
    switch (_phase) {
        case Phase::Wait:
            enter(Phase::Go, SlowestReaction);
            break;
        case Phase::Go:
            _times[_round] = SlowestReaction * 10;
            enter(Phase::Result, ResultSteps);
            break;
        case Phase::Result:
            if (++_round == Rounds) {
                _over = true;
                break;
            }
            [[fallthrough]];
        case Phase::TooSoon:
            // The same round again.
            enter(Phase::Wait, ShortestWait + static_cast<int>(game::random(LongestWait - ShortestWait)));
            break;
    }
}

void ReflexGame::presented()
{
    _redraw = false;
    if (_phase == Phase::Go && !_timing) {
        _timing   = true;
        _shown_at = GetHAL().millis();
    }
}

int ReflexGame::score() const
{
    return (std::accumulate(_times.begin(), _times.end(), 0) + Rounds / 2) / Rounds;
}

void ReflexGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    (void)progress;
    const bool go             = _phase == Phase::Go;
    const std::uint32_t color = go ? GoColor : Theme.background;
    canvas.fillScreen(color);
    gfx::fillSmoothCircle(canvas, 120, 104, 64, go ? 0x7CC578 : Theme.accent);
    gfx::fillSmoothCircle(canvas, 120, 104, 54, Theme.surface);

    std::string text = go ? "Now!" : "Wait";
    if (_phase == Phase::Result) {
        text = std::to_string(_times[std::min(_round, Rounds - 1)]);
    } else if (_phase == Phase::TooSoon) {
        text = "Oops";
    }
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.surface);
    canvas.setTextColor(go ? GoTextColor : Theme.text);
    canvas.setFont(&LargeFont);
    canvas.drawString(text.c_str(), 120, 102);

    canvas.setBaseColor(color);
    canvas.setTextColor(go ? GoTextColor : Theme.secondary);
    canvas.setFont(&HintFont);
    const char* hint = go ? "Press OK" : "Wait for green";
    if (_phase == Phase::Result) {
        hint = "ms";
    } else if (_phase == Phase::TooSoon) {
        hint = "Too soon";
    }
    canvas.drawString(hint, 120, 190);
    for (int index = 0; index < Rounds; ++index) {
        const bool done = index < _round || (index == _round && _phase == Phase::Result);
        gfx::fillSmoothCircle(canvas, 120 + (index - Rounds / 2) * 18, 220, 5,
                              done ? (go ? 0x7CC578 : Theme.accent) : (go ? 0xA4DBA6 : DotColor));
    }
}

}  // namespace reflex
