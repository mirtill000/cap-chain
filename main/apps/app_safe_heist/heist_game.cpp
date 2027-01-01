/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "heist_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/duo_game/this_device.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle        = 120;
constexpr int EarY          = 112;
constexpr float StopSeconds = 0.9F;
constexpr float NewsSeconds = 1.6F;
constexpr float RingSeconds = 0.45F;
constexpr int StepsPerState = 6;
constexpr int LastSeconds   = 10;

constexpr std::uint32_t Alert = 0xE8776B;
constexpr std::uint32_t Gold  = 0xF6C453;
constexpr std::uint32_t Soft  = 0xC9CAEA;
constexpr std::uint32_t White = 0xFFFFFF;

// The kinds of messages.
constexpr std::uint8_t Happened = 1;
constexpr std::uint8_t Stop     = 2;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};

std::uint8_t byte(float part)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(part, 0.0F, 1.0F) * 255.0F));
}

// An ear, for who listens.
void drawEar(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t outline, std::uint32_t skin)
{
    canvas.fillEllipse(x, y - 8, 24, 27, outline);
    gfx::fillSmoothCircle(canvas, x - 6, y + 20, 14, outline);
    canvas.fillEllipse(x, y - 8, 19, 22, skin);
    gfx::fillSmoothCircle(canvas, x - 6, y + 20, 9, skin);
    gfx::fillArc(canvas, x, y - 7, 12, 8, 180.0F, 400.0F, outline);
    gfx::drawWideLine(canvas, x + 8, y + 1, x - 2, y + 10, 2.0F, outline);
}

}  // namespace

namespace safe_heist {

HeistGame::HeistGame()  = default;
HeistGame::~HeistGame() = default;

void HeistGame::prepare(const duo::Round& round)
{
    // The hands feel better than the eyes: who has a motor listens. Two equal devices take turns.
    _turns = duo::HasMotor == round.partner.motor ? round.first() : !duo::HasMotor;
}

void HeistGame::start(const duo::Round&, std::uint32_t)
{
    _over        = false;
    _caught      = false;
    _score       = 0;
    _opened      = 0;
    _time        = 0.0F;
    _clicks      = 0;
    _stop_left   = 0.0F;
    _steps       = 0;
    _heard       = false;
    _strength    = 0.0F;
    _since_click = 9.0F;
    _alarm       = 0.0F;
    _found       = 0;
    _seconds     = static_cast<int>(safe_cracker::GameSeconds);
    _news_left   = 0.0F;
    if (!_turns) {
        _safe.reset();
        return;
    }
    if (_safe == nullptr) {
        _safe = std::make_unique<safe_cracker::SafeCrackerGame>(false);
    }
    _safe->start();
}

void HeistGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _stop_left = std::max(0.0F, _stop_left - Seconds);
    _news_left = std::max(0.0F, _news_left - Seconds);
    _since_click += Seconds;
    if (!_turns) {
        if (controls.ok || controls.previous || controls.next) {
            line.send({Stop});
            _stop_left = StopSeconds;
            audio::play_ui_sfx(audio::UiSfx::Confirm);
        }
        return;
    }

    motion_game::Controls hands{controls.motion};
    hands.ok       = controls.ok;
    hands.okTapped = controls.okTapped;
    _safe->step(hands);
    const auto& rules = _safe->rules();
    const auto events = _safe->events();
    _score            = rules.score();
    _opened           = rules.opened();
    const bool ticked = (events & safe_cracker::Tick) != 0;
    if (ticked) {
        ++_clicks;
    }
    if (ticked || ++_steps % StepsPerState == 0) {
        const bool dialing = rules.phase() == safe_cracker::Phase::Dialing;
        line.state({_clicks, byte(dialing ? rules.closeness() : 0.0F),
                    static_cast<std::uint8_t>(dialing && rules.onNumber() ? 1 : 0), byte(rules.alarm()),
                    static_cast<std::uint8_t>(rules.found()),
                    static_cast<std::uint8_t>(std::ceil(rules.secondsLeft()))});
    }
    constexpr std::uint8_t Told = safe_cracker::Found | safe_cracker::Wrong | safe_cracker::Opened |
                                  safe_cracker::NewSafe | safe_cracker::Caught | safe_cracker::TimeOver;
    if ((events & Told) != 0) {
        tell(events & Told, line);
    }
}

void HeistGame::tell(std::uint8_t events, duo::Line& line)
{
    line.send({Happened, events, static_cast<std::uint8_t>(_opened), static_cast<std::uint8_t>(_score & 0xFF),
               static_cast<std::uint8_t>(_score >> 8)});
    _caught = (events & safe_cracker::Caught) != 0;
    _over   = _caught || (events & safe_cracker::TimeOver) != 0;
}

void HeistGame::click(float closeness, bool on_number)
{
    // Stronger as the number is nearer. On it, as strong as it can be.
    _strength    = on_number ? 1.0F : closeness * 0.6F;
    _since_click = 0.0F;
    duo::feel::pulse(_strength);
    if (!duo::HasMotor) {
        const float tone = 260.0F + 1500.0F * _strength * _strength;
        audio::play_effect({EffectShape::Triangle, tone, tone * 0.7F, 0.03F, 0.15F + 0.3F * _strength, 0.0F});
    }
}

void HeistGame::receive(const duo::Message& message, duo::Line&)
{
    if (_turns) {
        if (message.size() == 1 && message[0] == Stop) {
            _stop_left = StopSeconds;
            audio::play_effect({EffectShape::Square, 988.0F, 988.0F, 0.08F, 0.3F, 0.0F});
            duo::feel::pulse(1.0F);
        }
        return;
    }
    if (message.size() != 5 || message[0] != Happened) {
        return;
    }
    const std::uint8_t events = message[1];
    _opened                   = message[2];
    _score                    = message[3] | message[4] << 8U;
    const auto news           = [this](const char* text) {
        _news      = text;
        _news_left = NewsSeconds;
    };
    if ((events & safe_cracker::Opened) != 0) {
        news("Open!");
        audio::play_effect({EffectShape::Triangle, 1047.0F, 1047.0F, 0.12F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 1568.0F, 1568.0F, 0.25F, 0.3F, 0.13F});
    } else if ((events & safe_cracker::Found) != 0) {
        news("Got one!");
        audio::play_effect({EffectShape::Triangle, 784.0F, 1175.0F, 0.13F, 0.3F, 0.0F});
    } else if ((events & safe_cracker::Wrong) != 0) {
        news("Not that one");
        audio::play_effect({EffectShape::Square, 160.0F, 110.0F, 0.2F, 0.3F, 0.0F});
    } else if ((events & safe_cracker::NewSafe) != 0) {
        news("Next safe");
    }
    if ((events & (safe_cracker::Caught | safe_cracker::TimeOver)) != 0) {
        _caught = (events & safe_cracker::Caught) != 0;
        _over   = true;
    }
}

void HeistGame::receiveState(const duo::Message& message)
{
    if (_turns || message.size() != 6) {
        return;
    }
    if (_heard && message[0] != _last) {
        click(static_cast<float>(message[1]) / 255.0F, message[2] != 0);
    }
    _heard   = true;
    _last    = message[0];
    _alarm   = static_cast<float>(message[3]) / 255.0F;
    _found   = message[4];
    _seconds = message[5];
}

/* --------------------------------- Drawing -------------------------------- */

void HeistGame::drawListener(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Theme.background);
    if (_since_click < RingSeconds) {
        // With a motor each click looks the same: it has to be felt.
        const float strength = duo::HasMotor ? 0.3F : _strength;
        const float part     = _since_click / RingSeconds;
        const auto color     = strength > 0.9F ? Gold : (strength > 0.3F ? Theme.accent : Soft);
        const int radius     = 46 + static_cast<int>(std::lround(part * (10.0F + 34.0F * strength)));
        gfx::fillSmoothCircle(canvas, Middle, EarY, radius, color);
        gfx::fillSmoothCircle(canvas, Middle, EarY, radius - 3 - static_cast<int>(std::lround((1.0F - part) * 9.0F)),
                              Theme.background);
    }
    gfx::fillSmoothCircle(canvas, Middle, EarY, 44, Theme.surface);
    drawEar(canvas, Middle + 2, EarY - 2, Theme.text, 0xFFD9C2);

    for (int index = 0; index < safe_cracker::NumbersPerSafe; ++index) {
        gfx::fillSmoothCircle(canvas, Middle + (index - 1) * 22, 24, 7, index < _found ? Gold : Soft);
    }
    gfx::fillSmoothRoundRect(canvas, 60, 190, 120, 12, 6, Soft);
    if (_alarm > 0.02F) {
        gfx::fillSmoothRoundRect(canvas, 60, 190, std::max(12, static_cast<int>(_alarm * 120.0F)), 12, 6, Alert);
    }
    const char* text = _stop_left > 0.0F ? "Stop!" : (_news_left > 0.0F ? _news : "OK says stop");
    write(canvas, text, Middle, 218, SmallFont, _stop_left > 0.0F ? Alert : Theme.text, Theme.background);
    write(canvas, std::to_string(_seconds).c_str(), 30, 120, HeaderFont,
          _seconds <= LastSeconds ? Alert : Theme.secondary, Theme.background);
    write(canvas, std::to_string(_score).c_str(), 210, 120, HeaderFont, Theme.secondary, Theme.background);
}

void HeistGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (!_turns || _safe == nullptr) {
        drawListener(canvas);
        return;
    }
    _safe->draw(canvas);
    if (_stop_left > 0.0F) {
        gfx::fillSmoothCircle(canvas, Middle, Middle, 40, Alert);
        write(canvas, "Stop!", Middle, Middle, TitleFont, White, Alert);
    }
}

void HeistGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    if (_turns) {
        if (_safe == nullptr) {
            _safe = std::make_unique<safe_cracker::SafeCrackerGame>(false);
        }
        _safe->drawHint(canvas, seconds);
        return;
    }
    const float part = std::fmod(seconds, 0.9F) / 0.9F;
    const bool gold  = static_cast<int>(seconds / 0.9F) % 4 == 3;
    const int radius = 46 + static_cast<int>(std::lround(part * (gold ? 30.0F : 14.0F)));
    gfx::fillSmoothCircle(canvas, Middle, 92, radius, gold ? Gold : Soft);
    gfx::fillSmoothCircle(canvas, Middle, 92, radius - 6, Theme.background);
    gfx::fillSmoothCircle(canvas, Middle, 92, 44, Theme.surface);
    drawEar(canvas, Middle + 2, 90, Theme.text, 0xFFD9C2);
}

}  // namespace safe_heist
