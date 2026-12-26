/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sand_game.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize       = 240;
constexpr int Middle           = ScreenSize / 2;
constexpr int CellSize         = ScreenSize / sand_art::GridSize;
constexpr float PaletteSeconds = 1.4F;
// Turning the device to guide the sand must not erase it.
constexpr float EraseFlick = 420.0F;

constexpr std::array<std::uint32_t, sand_art::ColorCount> SandColors = {0xF29BAE, 0xF6C453, 0x7CC7B4, 0x8FB8E8,
                                                                        0xB79BE0, 0xF2A66B, 0xA9CF7F, 0x7A6A8C};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};

std::uint32_t shaded(std::uint32_t color, float amount)
{
    std::uint32_t result = 0;
    for (const int shift : {16, 8, 0}) {
        const auto part = static_cast<float>((color >> shift) & 0xFFU) * amount;
        result |= static_cast<std::uint32_t>(std::min(255.0F, part)) << shift;
    }
    return result;
}

}  // namespace

namespace sand_art {

SandGame::SandGame()
{
    const auto native = [](std::uint32_t color) {
        return lgfx::swap565(static_cast<std::uint8_t>(color >> 16U), static_cast<std::uint8_t>(color >> 8U),
                             static_cast<std::uint8_t>(color));
    };
    _colors[0] = native(Theme.surface);
    for (std::size_t color = 0; color < SandColors.size(); ++color) {
        for (std::size_t shade = 0; shade < ShadeCount; ++shade) {
            _colors[1 + color * ShadeCount + shade] =
                native(shaded(SandColors[color], 0.93F + 0.045F * static_cast<float>(shade)));
        }
    }
}

void SandGame::start()
{
    _palette     = 0.0F;
    _sound_pause = 0.0F;
    _rules.start(GetHAL().randomU32());
}

void SandGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    _palette     = std::max(0.0F, _palette - motion_game::StepSeconds);
    _sound_pause = std::max(0.0F, _sound_pause - motion_game::StepSeconds);

    // Real gravity, not the calibrated tilt: the sand falls down.
    const auto& up = controls.motion.up();
    _rules.setGravity(-up.x, -up.y);
    if (controls.previous || controls.next) {
        _rules.chooseColor(controls.next ? 1 : -1);
        _palette = PaletteSeconds;
        audio::play_ui_sfx(audio::UiSfx::Navigate);
    }
    if (controls.okTapped) {
        _rules.pour(!_rules.pouring());
        audio::play_ui_sfx(audio::UiSfx::Confirm);
    }
    if (controls.motion.takeFlick() != motion::Flick::None && controls.motion.flickStrength() >= EraseFlick &&
        _rules.grains() > 0 && !_rules.shaking()) {
        _rules.shake();
        audio::play_effect({EffectShape::Noise, 5000.0F, 900.0F, 0.45F, 0.3F, 0.0F});
    }
    const auto events = _rules.step();
    if ((events & Blocked) != 0) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
    }
    if (_rules.pouring() && !_rules.flat() && _sound_pause <= 0.0F) {
        _sound_pause = 0.1F;
        audio::play_effect({EffectShape::Noise, 5200.0F, 4600.0F, 0.14F, 0.05F, 0.0F});
    }
}

void SandGame::drawPalette(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Width = 216;
    constexpr int Pace  = 26;
    // In from below, and out again.
    const float shown = std::min({1.0F, (PaletteSeconds - _palette) * 8.0F, _palette * 6.0F});
    const int y       = ScreenSize + 24 - static_cast<int>(std::lround(shown * 54.0F));
    canvas.fillSmoothRoundRect(Middle - Width / 2 - 3, y - 21, Width + 6, 42, 21, Theme.accent);
    canvas.fillSmoothRoundRect(Middle - Width / 2, y - 18, Width, 36, 18, Theme.surface);
    for (int color = 0; color < ColorCount; ++color) {
        const int x = Middle + color * Pace - (ColorCount - 1) * Pace / 2;
        if (color == _rules.color()) {
            canvas.fillSmoothCircle(x, y, 14, Theme.text);
            canvas.fillSmoothCircle(x, y, 11, Theme.surface);
        }
        canvas.fillSmoothCircle(x, y, 9, SandColors[static_cast<std::size_t>(color)]);
    }
}

void SandGame::draw(lgfx::LGFX_Sprite& canvas)
{
    std::array<std::uint16_t, static_cast<std::size_t>(ScreenSize) * CellSize> lines;
    for (int y = 0; y < GridSize; ++y) {
        const std::uint8_t* cells = _rules.row(y);
        for (std::size_t x = 0; x < GridSize; ++x) {
            const std::uint16_t color = _colors[cells[x]];
            for (std::size_t line = 0; line < CellSize; ++line) {
                lines[line * ScreenSize + x * CellSize]     = color;
                lines[line * ScreenSize + x * CellSize + 1] = color;
            }
        }
        canvas.pushImage(0, y * CellSize, ScreenSize, CellSize, reinterpret_cast<const lgfx::swap565_t*>(lines.data()));
    }

    // Where it comes from, in its color.
    const auto place = [](float cells) {
        return std::clamp(static_cast<int>(std::lround(cells * CellSize)), 13, ScreenSize - 13);
    };
    const int x = place(_rules.spoutX());
    const int y = place(_rules.spoutY());
    canvas.fillSmoothCircle(x, y, 12, Theme.text);
    canvas.fillSmoothCircle(x, y, _rules.pouring() ? 9 : 6, SandColors[static_cast<std::size_t>(_rules.color())]);

    const char* message = nullptr;
    if (_rules.flat() && (_rules.pouring() || _rules.grains() == 0)) {
        message = "Stand it up";
    } else if (_rules.grains() == 0 && !_rules.pouring()) {
        message = "OK to pour";
    }
    if (message != nullptr) {
        canvas.fillSmoothRoundRect(Middle - 62, Middle - 18, 124, 36, 18, Theme.background);
        write(canvas, message, Middle, Middle, SmallFont, Theme.text, Theme.background);
    }
    if (_palette > 0.0F) {
        drawPalette(canvas);
    }
}

void SandGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 92;
    // A box that leans: the sand stays level and falls straight down.
    const float lean = 24.0F * std::sin(seconds * 1.6F);
    motion_game::drawDevice(canvas, Middle, Y, lean, Theme.text, Theme.surface);
    const float level                             = lean * 0.5F * 3.14159265F / 180.0F;
    constexpr std::array<std::uint32_t, 3> Layers = {SandColors[2], SandColors[0], SandColors[1]};
    for (int layer = 0; layer < 3; ++layer) {
        const float half  = 40.0F - 3.0F * static_cast<float>(layer);
        const float below = 32.0F - 13.0F * static_cast<float>(layer);
        const auto from   = motion_game::around(lean + 90.0F, -half, Middle, Y);
        const auto to     = motion_game::around(lean + 90.0F, half, Middle, Y);
        const auto down   = motion_game::around(lean + 180.0F, below, 0, 0);
        const int bend    = static_cast<int>(std::lround(std::sin(level) * half * 0.6F));
        canvas.drawWideLine(from.x + down.x, from.y + down.y + bend, to.x + down.x, to.y + down.y - bend, 6.0F,
                            Layers[static_cast<std::size_t>(layer)]);
    }
    for (int grain = 0; grain < 4; ++grain) {
        const float fall = std::fmod(seconds * 1.2F + static_cast<float>(grain) * 0.25F, 1.0F);
        canvas.fillSmoothCircle(Middle, Y - 42 + static_cast<int>(fall * 38.0F), 3, SandColors[1]);
    }
}

}  // namespace sand_art
