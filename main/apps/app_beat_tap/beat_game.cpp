/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "beat_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>

using motion_game::write;

namespace {

constexpr int LaneWidth     = 66;
constexpr int LaneGap       = 9;
constexpr int LaneX         = (240 - beat_tap::Lanes * LaneWidth - (beat_tap::Lanes - 1) * LaneGap) / 2;
constexpr int LaneY         = 44;
constexpr int LaneBottom    = 232;
constexpr int LineY         = 196;
constexpr int NoteWidth     = 50;
constexpr int NoteHeight    = 20;
constexpr float FallSeconds = 1.7F;

constexpr std::uint32_t White                        = 0xFFFFFF;
constexpr std::uint32_t LifeColor                    = 0x7CC7A0;
constexpr std::uint32_t LowLifeColor                 = 0xEC6F5F;
constexpr std::uint32_t LaneColors[beat_tap::Lanes]  = {0xFCE4E0, 0xFDF1D6, 0xDFF1F7};
constexpr std::uint32_t PressColors[beat_tap::Lanes] = {0xF6C3BB, 0xF8DDA0, 0xB5DEEC};
constexpr std::uint32_t NoteColors[beat_tap::Lanes]  = {0xEC7F70, 0xEFB035, 0x4FA9CB};
constexpr const char* Labels[beat_tap::Lanes]        = {"PREV", "OK", "NEXT"};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

float hertzOf(int midi)
{
    return 440.0F * std::exp2(static_cast<float>(midi - 69) / 12.0F);
}

}  // namespace

namespace beat_tap {

void BeatGame::start()
{
    _rules.start(game::random(UINT32_MAX));
    std::fill(std::begin(_pressed), std::end(_pressed), 0.0F);
    _word      = "";
    _word_left = 0.0F;
    _pulse     = 0.0F;
}

std::string BeatGame::status() const
{
    // Away from the notes, which must always be seen.
    if (_word_left > 0.0F) {
        return _rules.combo() >= 5 ? std::string(_word) + "  " + std::to_string(_rules.combo()) : _word;
    }
    return _rules.combo() >= 5 ? std::to_string(_rules.combo()) + " in a row" : "";
}

bool BeatGame::input(input::KeyEvent event)
{
    using audio::EffectShape;
    int lane = -1;
    if (event == input::KeyEvent::Previous) {
        lane = 0;
    } else if (event == input::KeyEvent::OkPressed) {
        lane = 1;
    } else if (event == input::KeyEvent::Next) {
        lane = 2;
    }
    if (lane < 0) {
        return true;
    }
    const Note* note = _rules.press(lane);
    _pressed[lane]   = 1.0F;
    _marks[lane]     = note == nullptr ? Mark::Missed : note->mark;
    _word_left       = 0.5F;
    if (note == nullptr) {
        _word = "Oops";
        audio::play_effect({EffectShape::Triangle, 150.0F, 110.0F, 0.14F, 0.25F, 0.0F});
        return true;
    }
    _word           = note->mark == Mark::Perfect ? "Perfect" : "Good";
    const float low = hertzOf(note->midi);
    audio::play_effect({EffectShape::Triangle, low, low, 0.32F, 0.34F, 0.0F});
    if (note->mark == Mark::Perfect) {
        audio::play_effect({EffectShape::Sine, low * 2.0F, low * 2.0F, 0.2F, 0.12F, 0.0F});
    }
    return true;
}

void BeatGame::step()
{
    using audio::EffectShape;
    constexpr float Seconds = game::StepSeconds;
    const auto events       = _rules.step(Seconds);
    for (auto& pressed : _pressed) {
        pressed = std::max(0.0F, pressed - Seconds * 5.0F);
    }
    _word_left = std::max(0.0F, _word_left - Seconds);
    _pulse     = std::max(0.0F, _pulse - Seconds * 4.0F);
    if ((events & OnBeat) != 0) {
        const auto& beat = _rules.lastBeat();
        _pulse           = 1.0F;
        audio::play_effect({EffectShape::Sine, 150.0F, 55.0F, 0.12F, beat.number % 2 == 0 ? 0.4F : 0.22F, 0.0F});
        audio::play_effect({EffectShape::Noise, 7000.0F, 7000.0F, 0.04F, 0.08F, 0.0F});
        if (beat.number % 2 == 0) {
            const float bass = hertzOf(beat.bass + 12);
            audio::play_effect({EffectShape::Triangle, bass, bass, 0.4F, 0.2F, 0.0F});
        }
    }
    if ((events & Lost) != 0) {
        _word      = "Missed";
        _word_left = 0.5F;
    }
}

void BeatGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    const float now = _rules.time() + progress * game::StepSeconds;
    for (int lane = 0; lane < Lanes; ++lane) {
        const int x = LaneX + lane * (LaneWidth + LaneGap);
        canvas.fillRoundRect(x, LaneY, LaneWidth, LaneBottom - LaneY, 18, LaneColors[lane]);
        // Where to press, larger on the beat and when pressed.
        const int grow   = static_cast<int>(std::lround(2.0F * _pulse + 3.0F * _pressed[lane]));
        const bool lit   = _pressed[lane] > 0.0F;
        const auto color = lit ? (_marks[lane] == Mark::Missed ? 0xD8CBD2U : PressColors[lane]) : White;
        canvas.fillSmoothRoundRect(x + 6 - grow, LineY - 14 - grow, LaneWidth - 12 + 2 * grow, 28 + 2 * grow, 14 + grow,
                                   color);
        write(canvas, Labels[lane], x + LaneWidth / 2, 221, SmallFont, Theme.secondary, LaneColors[lane]);
    }
    for (const auto& note : _rules.notes()) {
        const float left = note.time - now;
        if (left > FallSeconds) {
            break;
        }
        if (left < -GoodSeconds || note.mark != Mark::Waiting) {
            continue;
        }
        const int x = LaneX + note.lane * (LaneWidth + LaneGap) + (LaneWidth - NoteWidth) / 2;
        const int y =
            LineY - static_cast<int>(std::lround(left / FallSeconds * static_cast<float>(LineY - LaneY - 12)));
        canvas.fillSmoothRoundRect(x, y - NoteHeight / 2, NoteWidth, NoteHeight, 10, NoteColors[note.lane]);
        canvas.fillRoundRect(x + 10, y - 5, NoteWidth - 20, 4, 2, White);
    }
    // What is left before the music stops.
    canvas.fillRoundRect(20, 34, 200, 6, 3, Theme.surface);
    canvas.fillRoundRect(20, 34, std::max(6, _rules.life() * 2), 6, 3, _rules.life() <= 30 ? LowLifeColor : LifeColor);
}

}  // namespace beat_tap
