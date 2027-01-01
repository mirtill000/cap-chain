/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "defuse_game.h"

#include "symbols.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle         = 120;
constexpr int StepsPerState  = 15;
constexpr float NewsSeconds  = 0.8F;
constexpr float FlashSeconds = 0.55F;
constexpr float DarkSeconds  = 0.25F;
constexpr float PauseSeconds = 1.3F;
// A button that is held repeats: it would be a mistake.
constexpr float ButtonSeconds = 0.3F;
constexpr int LastSeconds     = 20;

constexpr std::uint32_t Alert = 0xE4584F;
constexpr std::uint32_t Good  = 0x5DB36B;
constexpr std::uint32_t Soft  = 0xC3D7DE;
constexpr std::uint32_t Case  = 0x3F5F6C;
constexpr std::uint32_t White = 0xFFFFFF;
constexpr std::uint32_t Unlit = 0x5E7F8C;
constexpr std::uint32_t Lit   = 0xF6C453;
constexpr std::uint32_t Dark  = 0x2F4A55;

// The kinds of news.
constexpr std::uint8_t Happened = 1;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};

std::string clock(float seconds)
{
    const int left = static_cast<int>(std::ceil(seconds));
    char text[16]  = {};
    std::snprintf(text, sizeof(text), "%d:%02d", left / 60, left % 60);
    return text;
}

const char* nameOf(defuse::Button button)
{
    return button == defuse::Button::Left ? "Left" : (button == defuse::Button::Ok ? "OK" : "Right");
}

}  // namespace

namespace defuse {

void DefuseGame::prepare(const duo::Round& round)
{
    _holds = round.first();
    if (round.number == 0) {
        _defused = 0;
    }
}

void DefuseGame::start(const duo::Round& round, std::uint32_t)
{
    // Both have seen the same bombs.
    _level = _defused;
    _bomb.start(round.seed, _level);
    _steps      = 0;
    _chosen     = 0;
    _page       = 0;
    _time       = 0.0F;
    _flash_time = 0.0F;
    _since      = 0.0F;
    _wrong_left = 0.0F;
    _right_left = 0.0F;
}

void DefuseGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _flash_time += Seconds;
    _since += Seconds;
    _wrong_left = std::max(0.0F, _wrong_left - Seconds);
    _right_left = std::max(0.0F, _right_left - Seconds);
    if (!_holds) {
        const int turn = (controls.next || controls.ok ? 1 : 0) - (controls.previous ? 1 : 0);
        if (turn != 0) {
            _page = (_page + turn + KindCount) % KindCount;
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        }
        // Until the other one tells it again. It never explodes here first.
        _bomb.told(_bomb.stageNumber(), _bomb.mistakes(), std::max(0.0F, _bomb.secondsLeft() - Seconds));
        return;
    }
    const auto events = _bomb.step(Seconds);
    if (events != 0) {
        happen(events);
        if ((events & Exploded) != 0) {
            tell(events, line);
            return;
        }
    }
    touch(controls, line);
    if (++_steps % StepsPerState == 0 && !_bomb.over()) {
        const auto left = static_cast<int>(std::lround(_bomb.secondsLeft() * 10.0F));
        line.state({static_cast<std::uint8_t>(_bomb.stageNumber()), static_cast<std::uint8_t>(_bomb.mistakes()),
                    static_cast<std::uint8_t>(left & 0xFF), static_cast<std::uint8_t>(left >> 8)});
    }
}

void DefuseGame::touch(const duo::Controls& controls, duo::Line& line)
{
    std::uint8_t events = 0;
    const int turn      = (controls.next ? 1 : 0) - (controls.previous ? 1 : 0);
    const auto choose   = [this, turn](int count) {
        if (turn != 0) {
            _chosen = (_chosen + turn + count) % count;
            audio::play_ui_sfx(audio::UiSfx::Navigate);
        }
    };
    switch (_bomb.stage().kind) {
        case Kind::Wires:
            choose(WireCount);
            events = controls.ok ? _bomb.cutWire(_chosen) : 0;
            break;
        case Kind::Symbols:
            choose(KeyCount);
            events = controls.ok ? _bomb.pressKey(_chosen) : 0;
            break;
        case Kind::Lights:
            if ((controls.ok || turn != 0) && _since >= ButtonSeconds) {
                _since = 0.0F;
                events = _bomb.pressButton(controls.ok ? Button::Ok : (turn < 0 ? Button::Left : Button::Right));
            }
            break;
        case Kind::Dial:
            choose(10);
            events = controls.ok ? _bomb.setDial(_chosen) : 0;
            break;
    }
    if (events != 0) {
        happen(events);
        tell(events, line);
    }
}

void DefuseGame::tell(std::uint8_t events, duo::Line& line)
{
    const auto left = static_cast<int>(std::lround(_bomb.secondsLeft() * 10.0F));
    line.send({Happened, events, static_cast<std::uint8_t>(_bomb.stageNumber()),
               static_cast<std::uint8_t>(_bomb.mistakes()), static_cast<std::uint8_t>(left & 0xFF),
               static_cast<std::uint8_t>(left >> 8)});
}

void DefuseGame::happen(std::uint8_t events)
{
    if ((events & Exploded) != 0) {
        audio::play_effect({EffectShape::Noise, 700.0F, 90.0F, 0.9F, 0.6F, 0.0F});
        duo::feel::pulse(1.0F);
        return;
    }
    if ((events & Defused) != 0) {
        ++_defused;
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.1F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 988.0F, 988.0F, 0.1F, 0.3F, 0.11F});
        audio::play_effect({EffectShape::Sine, 1319.0F, 1319.0F, 0.3F, 0.3F, 0.22F});
        return;
    }
    if ((events & Wrong) != 0) {
        _wrong_left = NewsSeconds;
        _flash_time = 0.0F;
        audio::play_effect({EffectShape::Square, 160.0F, 110.0F, 0.3F, 0.3F, 0.0F});
        duo::feel::pulse(0.9F);
    } else if ((events & Solved) != 0) {
        _right_left = NewsSeconds;
        _chosen     = 0;
        _flash_time = 0.0F;
        // The button that solved this one must not count for the next one.
        _since = 0.0F;
        audio::play_effect({EffectShape::Triangle, 784.0F, 1175.0F, 0.15F, 0.3F, 0.0F});
    } else if ((events & Right) != 0) {
        audio::play_effect({EffectShape::Triangle, 660.0F, 660.0F, 0.06F, 0.25F, 0.0F});
    } else if ((events & Tick) != 0) {
        const bool last = _bomb.secondsLeft() <= static_cast<float>(LastSeconds);
        audio::play_effect(
            {EffectShape::Triangle, last ? 1320.0F : 990.0F, last ? 1320.0F : 990.0F, 0.02F, last ? 0.3F : 0.1F, 0.0F});
    }
}

void DefuseGame::receive(const duo::Message& message, duo::Line&)
{
    if (_holds || message.size() != 6 || message[0] != Happened || _bomb.over()) {
        return;
    }
    const std::uint8_t events = message[1];
    _bomb.told(message[2], message[3], static_cast<float>(message[4] | message[5] << 8U) / 10.0F);
    happen(events);
    if ((events & (Defused | Exploded)) != 0) {
        _bomb.end((events & Defused) != 0);
    }
}

void DefuseGame::receiveState(const duo::Message& message)
{
    // An older one could undo what was just told.
    if (!_holds && message.size() == 4 && message[0] >= _bomb.stageNumber() && message[1] >= _bomb.mistakes()) {
        _bomb.told(message[0], message[1], static_cast<float>(message[2] | message[3] << 8U) / 10.0F);
    }
}

std::string DefuseGame::result() const
{
    return _bomb.defused() ? clock(_bomb.secondsLeft()) : "Boom!";
}

std::string DefuseGame::summary() const
{
    if (_bomb.defused()) {
        return "Defused, level " + std::to_string(_level + 1);
    }
    return _bomb.mistakes() >= Mistakes ? "Too many mistakes" : "Time is up";
}

/* --------------------------------- Drawing -------------------------------- */

void DefuseGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    const bool last = _bomb.secondsLeft() <= static_cast<float>(LastSeconds);
    write(canvas, clock(_bomb.secondsLeft()).c_str(), Middle, 22, TitleFont, last ? Alert : Theme.text,
          Theme.background);
    for (int index = 0; index < Mistakes; ++index) {
        gfx::fillSmoothCircle(canvas, 176 + index * 18, 22, 6, index < _bomb.mistakes() ? Alert : Soft);
    }
    // One for each part of the bomb.
    for (int index = 0; index < _bomb.stages(); ++index) {
        gfx::fillSmoothRoundRect(canvas, 18 + index * 10, 15, 7, 14, 3, index < _bomb.stageNumber() ? Good : Soft);
    }
}

void DefuseGame::drawWires(lgfx::LGFX_Sprite& canvas) const
{
    const auto& wires = _bomb.stage().wires;
    for (int index = 0; index < WireCount; ++index) {
        const int y       = 68 + index * 27;
        const bool chosen = index == _chosen;
        if (chosen) {
            gfx::fillSmoothRoundRect(canvas, 26, y - 12, 188, 24, 12, Unlit);
        }
        gfx::fillSmoothCircle(canvas, 42, y, 7, Soft);
        gfx::fillSmoothCircle(canvas, 198, y, 7, Soft);
        gfx::fillSmoothRoundRect(canvas, 42, y - 4, 156, 8, 4, colorOf(wires[static_cast<std::size_t>(index)]));
    }
}

void DefuseGame::drawKeys(lgfx::LGFX_Sprite& canvas) const
{
    const auto& keys = _bomb.stage().keys;
    for (int index = 0; index < KeyCount; ++index) {
        const int x       = Middle + (index % 2 == 0 ? -42 : 42);
        const int y       = index < 2 ? 86 : 158;
        const bool down   = (_bomb.keysDown() & (1U << static_cast<unsigned>(index))) != 0;
        const bool chosen = index == _chosen;
        const auto color  = down ? Good : White;
        if (chosen) {
            gfx::fillSmoothRoundRect(canvas, x - 38, y - 34, 76, 68, 20, Lit);
        }
        gfx::fillSmoothRoundRect(canvas, x - 34, y - 30, 68, 60, 16, color);
        drawSymbol(canvas, keys[static_cast<std::size_t>(index)], x, y, down ? White : Theme.text, color);
    }
}

void DefuseGame::drawLights(lgfx::LGFX_Sprite& canvas) const
{
    const auto& flashes = _bomb.stage().flashes;
    const auto count    = static_cast<float>(flashes.size());
    const float time    = std::fmod(_flash_time, count * (FlashSeconds + DarkSeconds) + PauseSeconds);
    const auto index    = static_cast<std::size_t>(time / (FlashSeconds + DarkSeconds));
    const bool lit =
        index < flashes.size() && time - static_cast<float>(index) * (FlashSeconds + DarkSeconds) < FlashSeconds;
    gfx::fillSmoothCircle(canvas, Middle, 112, 48, Unlit);
    gfx::fillSmoothCircle(canvas, Middle, 112, 42, lit ? colorOf(flashes[index]) : Dark);
    if (lit) {
        gfx::fillSmoothCircle(canvas, Middle - 15, 97, 8, White);
        write(canvas, nameOf(flashes[index]), Middle, 116, SmallFont,
              flashes[index] == Color::Yellow ? Theme.text : White, colorOf(flashes[index]));
    }
    // How many there are, and those already answered.
    const int left = Middle - (static_cast<int>(flashes.size()) - 1) * 10;
    for (int place = 0; place < static_cast<int>(flashes.size()); ++place) {
        gfx::fillSmoothCircle(canvas, left + place * 20, 178, 6, place < _bomb.answered() ? Good : Unlit);
    }
}

void DefuseGame::drawDial(lgfx::LGFX_Sprite& canvas) const
{
    const auto& stage   = _bomb.stage();
    const char letter[] = {static_cast<char>('A' + stage.letter), 0};
    gfx::fillSmoothRoundRect(canvas, 40, 62, 66, 60, 14, White);
    write(canvas, letter, 73, 92, LargeFont, Theme.text, White);
    for (int lamp = 0; lamp < LampCount; ++lamp) {
        gfx::fillSmoothCircle(canvas, 132 + lamp * 28, 92, 10, lamp < stage.lamps ? Lit : Unlit);
    }
    gfx::fillSmoothRoundRect(canvas, 40, 134, 160, 54, 16, Unlit);
    gfx::fillSmoothRoundRect(canvas, 94, 130, 52, 62, 14, White);
    write(canvas, std::to_string(_chosen).c_str(), Middle, 161, LargeFont, Theme.text, White);
    write(canvas, std::to_string((_chosen + 9) % 10).c_str(), 67, 161, HeaderFont, Soft, Unlit);
    write(canvas, std::to_string((_chosen + 1) % 10).c_str(), 173, 161, HeaderFont, Soft, Unlit);
}

void DefuseGame::drawPage(lgfx::LGFX_Sprite& canvas) const
{
    const auto& manual = _bomb.manual();
    gfx::fillSmoothRoundRect(canvas, 8, 42, 224, 172, 18, Theme.surface);
    const auto title = [&canvas](const char* text) {
        write(canvas, text, Middle, 57, SmallFont, Theme.accent, Theme.surface);
    };
    switch (static_cast<Kind>(_page)) {
        case Kind::Wires:
            title("Wires: the first true rule");
            for (int index = 0; index < static_cast<int>(manual.wires.size()); ++index) {
                const auto& rule = manual.wires[static_cast<std::size_t>(index)];
                const int y      = 78 + index * 35;
                write(canvas, rule.condition().c_str(), 20, y, SmallFont, Theme.secondary, Theme.surface,
                      lgfx::textdatum_t::middle_left);
                write(canvas, rule.action().c_str(), 36, y + 17, SmallFont, Theme.text, Theme.surface,
                      lgfx::textdatum_t::middle_left);
            }
            break;
        case Kind::Symbols:
            title("Symbols: row with all four");
            for (int row = 0; row < RowCount; ++row) {
                const int y = 90 + row * 46;
                gfx::fillSmoothRoundRect(canvas, 14, y - 20, 212, 40, 12, Theme.background);
                for (int place = 0; place < RowLength; ++place) {
                    drawSymbol(canvas, manual.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(place)],
                               33 + place * 35, y, Theme.text, Theme.background);
                }
            }
            break;
        case Kind::Lights:
            title("Lights: a button for each");
            for (int index = 0; index < LightColors; ++index) {
                const int y      = 84 + index * 31;
                const auto color = static_cast<Color>(index);
                gfx::fillSmoothCircle(canvas, 40, y, 11, colorOf(color));
                write(canvas, nameOf(color), 62, y, SmallFont, Theme.text, Theme.surface,
                      lgfx::textdatum_t::middle_left);
                gfx::fillSmoothRoundRect(canvas, 140, y - 13, 74, 26, 13, Theme.background);
                write(canvas, ::nameOf(manual.lights[static_cast<std::size_t>(index)]), 177, y, SmallFont, Theme.text,
                      Theme.background);
            }
            break;
        case Kind::Dial:
            title("Dial: letter and lamps lit");
            for (int lamps = 0; lamps < LampCount; ++lamps) {
                const int x = 92 + lamps * 52;
                for (int lamp = 0; lamp <= lamps; ++lamp) {
                    gfx::fillSmoothCircle(canvas, x + lamp * 12 - lamps * 6, 82, 5, Lit);
                }
            }
            for (int letter = 0; letter < LetterCount; ++letter) {
                const int y        = 112 + letter * 34;
                const char name[2] = {static_cast<char>('A' + letter), 0};
                write(canvas, name, 40, y, TitleFont, Theme.accent, Theme.surface);
                for (int lamps = 0; lamps < LampCount; ++lamps) {
                    gfx::fillSmoothRoundRect(canvas, 92 + lamps * 52 - 20, y - 14, 40, 28, 10, Theme.background);
                    write(canvas,
                          std::to_string(manual.dial[static_cast<std::size_t>(letter)][static_cast<std::size_t>(lamps)])
                              .c_str(),
                          92 + lamps * 52, y, HeaderFont, Theme.text, Theme.background);
                }
            }
            break;
    }
    for (int page = 0; page < KindCount; ++page) {
        const bool here = page == _page;
        gfx::fillSmoothRoundRect(canvas, Middle - 33 + page * 18 - (here ? 4 : 0), 223, here ? 16 : 8, 8, 4,
                                 here ? Theme.text : Theme.secondary);
    }
}

void DefuseGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Theme.background);
    drawTop(canvas);
    if (!_holds) {
        drawPage(canvas);
        return;
    }
    const auto edge = _wrong_left > 0.0F ? Alert : (_right_left > 0.0F ? Good : Case);
    gfx::fillSmoothRoundRect(canvas, 10, 42, 220, 162, 24, edge);
    gfx::fillSmoothRoundRect(canvas, 16, 48, 208, 150, 19, Case);
    const char* help = "";
    switch (_bomb.stage().kind) {
        case Kind::Wires:
            drawWires(canvas);
            help = "OK cuts the wire";
            break;
        case Kind::Symbols:
            drawKeys(canvas);
            help = "OK presses the key";
            break;
        case Kind::Lights:
            drawLights(canvas);
            help = "Left, OK or Right";
            break;
        case Kind::Dial:
            drawDial(canvas);
            help = "OK sets the number";
            break;
    }
    write(canvas, _wrong_left > 0.0F ? "Wrong, 10 seconds less" : help, Middle, 221, SmallFont,
          _wrong_left > 0.0F ? Alert : Theme.secondary, Theme.background);
}

void DefuseGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    if (_holds) {
        gfx::fillSmoothCircle(canvas, Middle, 100, 46, Theme.text);
        gfx::fillSmoothCircle(canvas, Middle, 100, 40, Case);
        gfx::fillSmoothRoundRect(canvas, Middle - 13, 44, 26, 16, 5, Theme.text);
        gfx::drawWideLine(canvas, Middle, 46, Middle + 20, 30, 2.5F, Theme.text);
        gfx::fillSmoothCircle(canvas, Middle + 22, 28, 4 + static_cast<int>(2.0F * std::sin(seconds * 9.0F)), Lit);
        gfx::fillSmoothRoundRect(canvas, Middle - 30, 84, 60, 30, 8, Dark);
        write(canvas, static_cast<int>(seconds * 2.0F) % 2 == 0 ? "2:30" : "2 30", Middle, 99, HeaderFont, Lit, Dark);
        return;
    }
    gfx::fillSmoothRoundRect(canvas, Middle - 58, 44, 116, 100, 12, Theme.text);
    gfx::fillSmoothRoundRect(canvas, Middle - 52, 50, 50, 88, 7, Theme.surface);
    gfx::fillSmoothRoundRect(canvas, Middle + 2, 50, 50, 88, 7, Theme.surface);
    const auto symbol = static_cast<Symbol>(static_cast<int>(seconds / 1.2F) % SymbolCount);
    drawSymbol(canvas, symbol, Middle - 27, 76, Theme.text, Theme.surface);
    for (int line = 0; line < 5; ++line) {
        gfx::fillSmoothRoundRect(canvas, Middle + 9, 62 + line * 15, line % 2 == 0 ? 36 : 26, 5, 2, Soft);
        if (line > 2) {
            gfx::fillSmoothRoundRect(canvas, Middle - 45, 62 + line * 15, 36, 5, 2, Soft);
        }
    }
}

}  // namespace defuse
