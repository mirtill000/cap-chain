/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "fishing_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/gfx/image.h>
#include <apps/common/gfx/image_reader.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::Point;
using motion_game::write;

namespace {

constexpr int ScreenSize      = 240;
constexpr int Middle          = ScreenSize / 2;
constexpr int Horizon         = 88;
constexpr int PierTop         = 206;
constexpr float LastSeconds   = 10.0F;
constexpr int FishPerPage     = 4;
constexpr float TensionWarn   = 0.6F;
constexpr float TensionDanger = 0.82F;

constexpr std::uint32_t Sky      = 0xD5EDF3;
constexpr std::uint32_t Sun      = 0xFBE7A8;
constexpr std::uint32_t FarHill  = 0xB5D9C6;
constexpr std::uint32_t NearHill = 0x94C8AC;
constexpr std::uint32_t Lake     = 0x86C5D8;
constexpr std::uint32_t DeepLake = 0x72B6CE;
constexpr std::uint32_t Wave     = 0xB2DDE8;
constexpr std::uint32_t Shadow   = 0x4F8FA8;
constexpr std::uint32_t Wood     = 0xD8B898;
constexpr std::uint32_t WoodEdge = 0xB59272;
constexpr std::uint32_t Float    = 0xE9697B;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Good     = 0x7CC7A0;
constexpr std::uint32_t Warn     = 0xF6C453;
constexpr std::uint32_t Danger   = 0xD9485A;
constexpr std::uint32_t Unknown  = 0xC9DEE2;

const lgfx::LVGLFont TinyFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont BigFont{&font_noto_sans_semibold_24};

constexpr std::array<const gfx_image_dsc_t*, gone_fishing::AllFish.size()> Images = {
    &image_fish_pebble,  &image_fish_sunny,    &image_fish_minty,   &image_fish_stripes,
    &image_fish_blossom, &image_fish_whiskers, &image_fish_moonfin, &image_fish_old_king,
};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

// Everything that is not the background, in one color.
void drawOutline(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y)
{
    std::array<std::uint16_t, 100> row;
    if (image.width > row.size()) {
        return;
    }
    gfx::ImageReader reader(image);
    std::uint16_t background = 0;
    for (int line = 0; line < image.height && reader.read(row.data(), image.width); ++line) {
        if (line == 0) {
            background = row[0];
        }
        int from = -1;
        for (int column = 0; column <= image.width; ++column) {
            const bool inside = column < image.width && row[static_cast<std::size_t>(column)] != background;
            if (inside && from < 0) {
                from = column;
            } else if (!inside && from >= 0) {
                canvas.drawFastHLine(x + from, y + line, column - from, Unknown);
                from = -1;
            }
        }
    }
}

// A line with a bend in the middle.
void drawCurve(lgfx::LGFX_Sprite& canvas, Point from, Point bend, Point to, float first, float last,
               std::uint32_t color)
{
    constexpr int Parts = 10;
    Point old           = from;
    for (int index = 1; index <= Parts; ++index) {
        const float part = static_cast<float>(index) / Parts;
        const float rest = 1.0F - part;
        const auto mix   = [part, rest](int start, int middle, int end) {
            return rounded(rest * rest * static_cast<float>(start) + 2.0F * rest * part * static_cast<float>(middle) +
                             part * part * static_cast<float>(end));
        };
        const Point next = {mix(from.x, bend.x, to.x), mix(from.y, bend.y, to.y)};
        gfx::drawWideLine(canvas, old.x, old.y, next.x, next.y, first + (last - first) * part, color);
        old = next;
    }
}

void drawFloat(lgfx::LGFX_Sprite& canvas, int x, int y, float size)
{
    gfx::fillSmoothCircle(canvas, x, y, std::max(2, rounded(7.0F * size)), White);
    gfx::fillSmoothCircle(canvas, x, y - rounded(2.0F * size), std::max(2, rounded(5.0F * size)), Float);
}

void drawPill(lgfx::LGFX_Sprite& canvas, const char* text, int y, std::uint32_t color, std::uint32_t background)
{
    canvas.setFont(&SmallFont);
    const int width = canvas.textWidth(text) + 30;
    gfx::fillSmoothRoundRect(canvas, Middle - width / 2, y - 15, width, 30, 15, background);
    write(canvas, text, Middle, y, SmallFont, color, background);
}

}  // namespace

namespace gone_fishing {

FishingGame::FishingGame() : _album(Album::parse(GetHAL().loadAppText(AlbumKey)))
{
}

void FishingGame::save()
{
    if (_album_changed && GetHAL().saveAppText(AlbumKey, _album.serialize())) {
        _album_changed = false;
    }
}

void FishingGame::start()
{
    _new_fish     = false;
    _new_size     = false;
    _time         = 0.0F;
    _nibble       = 0.0F;
    _reel_pause   = 0.0F;
    _splash_pause = 0.0F;
    _swing        = 0.0F;
    _sway         = 0.0F;
    _drops.clear();
    _rules.start(GetHAL().randomU32());
}

FishingGame::Place FishingGame::placeAt(float distance) const
{
    const float near = 1.0F - std::clamp(distance / LongestLine, 0.0F, 1.0F);
    return {static_cast<float>(Middle) - 6.0F + _sway * (0.4F + 0.6F * near),
            static_cast<float>(Horizon) + 14.0F + 98.0F * near * near, 0.5F + 0.6F * near};
}

void FishingGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _nibble       = std::max(0.0F, _nibble - Seconds);
    _reel_pause   = std::max(0.0F, _reel_pause - Seconds);
    _splash_pause = std::max(0.0F, _splash_pause - Seconds);
    _swing -= _swing * std::min(1.0F, Seconds * 5.0F);
    _drops.step(Seconds, 260.0F);

    Input input;
    input.reel = controls.okHeld;
    if (controls.motion.takeFlick() != motion::Flick::None) {
        input.flick = controls.motion.flickStrength();
    }
    showEvents(_rules.step(input, Seconds));

    const float side = _rules.pulling() ? std::sin(_time * 5.0F) * 46.0F : 0.0F;
    _sway += (side - _sway) * std::min(1.0F, Seconds * 3.0F);
    if (_rules.phase() != Phase::Reeling) {
        return;
    }
    if (input.reel && _reel_pause <= 0.0F) {
        // Higher and higher: the line can be heard before it breaks.
        const float tension = _rules.tension();
        _reel_pause         = 0.09F;
        audio::play_effect({audio::EffectShape::Triangle, 420.0F + 900.0F * tension * tension,
                            380.0F + 900.0F * tension * tension, 0.03F, 0.22F, 0.0F});
    }
    if (_rules.pulling() && _splash_pause <= 0.0F) {
        _splash_pause     = 0.16F;
        const Place place = placeAt(_rules.distance());
        for (const float way : {-1.0F, 0.0F, 1.0F}) {
            _drops.add({place.x + way * 5.0F, place.y, way * 34.0F, -80.0F * place.size, 0.5F, 0.5F, 4.0F, White});
        }
    }
}

void FishingGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    const Place place = placeAt(_rules.distance());
    if ((events & Cast) != 0) {
        _swing = 1.0F;
        audio::play_effect({EffectShape::Noise, 1500.0F, 4000.0F, 0.25F, 0.2F, 0.0F});
    }
    if ((events & Splash) != 0) {
        audio::play_effect({EffectShape::Sine, 900.0F, 300.0F, 0.12F, 0.3F, 0.0F});
        _drops.burst(place.x, place.y, 8, 50.0F, 0.5F, 3.0F, White, GetHAL().randomU32());
    }
    if ((events & Nibble) != 0) {
        _nibble = 0.35F;
        audio::play_effect({EffectShape::Sine, 520.0F, 440.0F, 0.05F, 0.14F, 0.0F});
    }
    if ((events & Bitten) != 0) {
        for (const float delay : {0.0F, 0.12F, 0.24F}) {
            audio::play_effect({EffectShape::Square, 988.0F, 1319.0F, 0.08F, 0.22F, delay});
        }
        _drops.burst(place.x, place.y, 10, 80.0F, 0.6F, 4.0F, White, GetHAL().randomU32());
    }
    if ((events & Hooked) != 0) {
        _swing = -1.0F;
        audio::play_effect({EffectShape::Triangle, 330.0F, 660.0F, 0.15F, 0.3F, 0.0F});
    }
    if ((events & PullStart) != 0) {
        audio::play_effect({EffectShape::Noise, 900.0F, 500.0F, 0.3F, 0.25F, 0.0F});
    }
    if ((events & Escaped) != 0) {
        audio::play_effect({EffectShape::Triangle, 392.0F, 165.0F, 0.35F, 0.3F, 0.0F});
    }
    if ((events & Landed) != 0) {
        _new_fish      = _album.size(_rules.fish()) == 0;
        _new_size      = _album.add(_rules.fish(), _rules.size());
        _album_changed = _album_changed || _new_size;
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.1F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.1F, 0.3F, 0.1F});
        audio::play_effect({EffectShape::Sine, 1319.0F, 1319.0F, _new_fish ? 0.35F : 0.15F, 0.3F, 0.2F});
    }
}

std::string FishingGame::summary() const
{
    return std::to_string(_rules.caught()) + " fish caught";
}

/* --------------------------------- Drawing -------------------------------- */

void FishingGame::drawLake(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillRect(0, 0, ScreenSize, Horizon, Sky);
    gfx::fillSmoothCircle(canvas, 190, 58, 18, Sun);
    gfx::fillSmoothCircle(canvas, 40, Horizon + 40, 72, FarHill);
    gfx::fillSmoothCircle(canvas, 150, Horizon + 78, 104, FarHill);
    gfx::fillSmoothCircle(canvas, 226, Horizon + 50, 70, NearHill);
    gfx::fillSmoothCircle(canvas, -4, Horizon + 62, 76, NearHill);
    canvas.fillRect(0, Horizon, ScreenSize, 42, DeepLake);
    canvas.fillRect(0, Horizon + 42, ScreenSize, ScreenSize - Horizon - 42, Lake);
    // Longer and faster near the pier.
    for (int index = 0; index < 9; ++index) {
        const float near = static_cast<float>(index) / 8.0F;
        const int y      = Horizon + 10 + rounded(near * near * 100.0F);
        const int width  = 14 + rounded(near * 26.0F);
        const float way  = _time * (4.0F + 7.0F * near) + static_cast<float>(index * 97);
        const int x      = static_cast<int>(way) % (ScreenSize + 60) - 50;
        gfx::fillSmoothRoundRect(canvas, x, y, width, 3, 1, Wave);
        gfx::fillSmoothRoundRect(canvas, (x + 150) % (ScreenSize + 60) - 50, y + 4, width * 2 / 3, 3, 1, Wave);
    }
    canvas.fillRect(56, PierTop, 128, ScreenSize - PierTop, WoodEdge);
    for (int plank = 0; plank < 3; ++plank) {
        gfx::fillSmoothRoundRect(canvas, 52, PierTop + 2 + plank * 13, 136, 10, 4, Wood);
    }
}

void FishingGame::drawLine(lgfx::LGFX_Sprite& canvas) const
{
    const Phase phase    = _rules.phase();
    const float tension  = phase == Phase::Reeling ? _rules.tension() : 0.0F;
    const Place place    = placeAt(_rules.distance());
    const bool line_out  = phase == Phase::Waiting || phase == Phase::Bite || phase == Phase::Reeling;
    const float swing    = _swing * 34.0F;
    const Point handle   = {198, 246};
    const Point tip      = {rounded(170.0F - swing * 0.8F - tension * 34.0F),
                            rounded(112.0F + std::abs(swing) * 0.4F + tension * 44.0F)};
    const Point rod_bend = {rounded(192.0F - swing * 0.2F), rounded(164.0F - tension * 26.0F)};

    if (phase == Phase::Casting) {
        // Up and then down to the water.
        const float part = _rules.phaseSeconds() / CastSeconds;
        const float x    = static_cast<float>(tip.x) + (place.x - static_cast<float>(tip.x)) * part;
        const float y    = static_cast<float>(tip.y) + (place.y - static_cast<float>(tip.y)) * part -
                        std::sin(part * 3.14159F) * 60.0F;
        const Point end = {rounded(x), rounded(y)};
        drawCurve(canvas, tip, {(tip.x + end.x) / 2, std::min(tip.y, end.y) - 10}, end, 0.7F, 0.7F, White);
        drawFloat(canvas, end.x, end.y, 1.1F + (place.size - 1.1F) * part);
    } else if (line_out) {
        const int x = rounded(place.x);
        int y       = rounded(place.y + std::sin(_time * 2.4F) * 1.5F);
        if (phase == Phase::Reeling) {
            // What it is stays a surprise.
            const float strength = AllFish[_rules.fish()].strength;
            const int length     = rounded((13.0F + 17.0F * strength) * place.size);
            const int tail       = rounded(std::sin(_time * (_rules.pulling() ? 22.0F : 9.0F)) * 4.0F * place.size);
            canvas.fillEllipse(x, y + 3, length, std::max(3, length * 2 / 5), Shadow);
            canvas.fillTriangle(x + length - 3, y + 3, x + length + length / 2, y - length / 3 + tail,
                                x + length + length / 2, y + length / 3 + 6 + tail, Shadow);
        } else {
            y += phase == Phase::Bite ? 6 : (_nibble > 0.0F ? 3 : 0);
            const float ring = std::fmod(_time * (phase == Phase::Bite ? 2.5F : 0.7F), 1.0F);
            const int reach  = rounded((8.0F + 18.0F * ring) * place.size);
            canvas.drawEllipse(x, y + 2, reach, std::max(1, reach / 3), Wave);
            drawFloat(canvas, x, y, place.size * (phase == Phase::Bite ? 0.7F : 1.0F));
        }
        const float slack = phase == Phase::Reeling ? (1.0F - tension) * 22.0F : 26.0F;
        drawCurve(canvas, tip, {(tip.x + x) / 2, (tip.y + y) / 2 + rounded(slack)}, {x, y}, 0.7F, 0.7F,
                  tension >= TensionDanger ? Danger : White);
        if (phase == Phase::Bite) {
            const int jump = rounded(std::abs(std::sin(_time * 12.0F)) * 6.0F);
            const int up   = std::max(50, y - 40) - jump;
            gfx::fillSmoothCircle(canvas, x, up, 19, White);
            gfx::fillSmoothRoundRect(canvas, x - 3, up - 11, 6, 14, 3, Danger);
            gfx::fillSmoothCircle(canvas, x, up + 9, 3, Danger);
        }
    } else {
        // The float hangs from the rod.
        const int sway = rounded(std::sin(_time * 2.0F) * 4.0F);
        drawCurve(canvas, tip, {tip.x, tip.y + 20}, {tip.x + sway, tip.y + 36}, 0.7F, 0.7F, White);
        drawFloat(canvas, tip.x + sway, tip.y + 40, 1.0F);
    }
    drawCurve(canvas, handle, rod_bend, tip, 5.0F, 1.6F, Theme.text);
}

void FishingGame::drawTension(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int X      = 12;
    constexpr int Top    = 48;
    constexpr int Height = 140;
    constexpr int Width  = 20;
    const float tension  = _rules.tension();
    gfx::fillSmoothRoundRect(canvas, X - 4, Top - 4, Width + 8, Height + 8, 14, White);
    const auto at = [](float part) { return Top + Height - rounded(part * Height); };
    gfx::fillSmoothRoundRect(canvas, X, Top, Width, Height, 10, Good);
    gfx::fillSmoothRoundRect(canvas, X, Top, Width, 30, 10, Danger);
    canvas.fillRect(X, at(TensionDanger), Width, at(TensionWarn) - at(TensionDanger), Warn);
    canvas.fillRect(X, Top + 12, Width, at(TensionDanger) - Top - 12, Danger);
    // The needle.
    const int y = std::clamp(at(tension), Top + 4, Top + Height - 4);
    gfx::fillSmoothRoundRect(canvas, X - 6, y - 5, Width + 12, 10, 5, Theme.text);
}

void FishingGame::drawMessage(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Y = 222;
    switch (_rules.phase()) {
        case Phase::Ready:
            drawPill(canvas, "Flick to cast", Y, Theme.text, Theme.surface);
            break;
        case Phase::Waiting:
            drawPill(canvas, "Wait...", Y, Theme.secondary, Theme.surface);
            break;
        case Phase::Bite:
            drawPill(canvas, "Pull!", Y, White, Danger);
            break;
        case Phase::Reeling:
            if (_rules.pulling()) {
                drawPill(canvas, "Let go!", Y, White, Danger);
            } else {
                drawPill(canvas, "Hold OK", Y, Theme.text, Theme.surface);
            }
            break;
        case Phase::Lost: {
            constexpr std::array<const char*, 4> Texts = {"Too early", "Too late", "The line broke", "It got away"};
            drawPill(canvas, Texts[static_cast<std::size_t>(_rules.loss())], Middle, Theme.text, Theme.surface);
            break;
        }
        default:
            break;
    }
}

void FishingGame::drawCatch(lgfx::LGFX_Sprite& canvas) const
{
    const auto& image = *Images[_rules.fish()];
    const float grown = std::min(1.0F, _rules.phaseSeconds() * 6.0F);
    const int y       = 50 + rounded((1.0F - grown) * 60.0F);
    gfx::fillSmoothRoundRect(canvas, 39, y - 5, 162, 160, 27, Theme.accent);
    gfx::fillSmoothRoundRect(canvas, 44, y, 152, 150, 22, Theme.surface);
    gfx::drawImage(canvas, image, Middle - image.width / 2, y + 14);
    write(canvas, AllFish[_rules.fish()].name, Middle, y + 86, HeaderFont, Theme.text, Theme.surface);
    write(canvas, (std::to_string(_rules.size()) + " cm").c_str(), Middle, y + 108, SmallFont, Theme.secondary,
          Theme.surface);
    write(canvas, ("+" + std::to_string(_rules.lastPoints())).c_str(), Middle, y + 131, BigFont, Theme.text,
          Theme.surface);
    if (_new_fish || _new_size) {
        const char* text = _new_fish ? "New!" : "Largest!";
        const int width  = _new_fish ? 52 : 78;
        gfx::fillSmoothRoundRect(canvas, 208 - width, y - 14, width, 28, 14, Warn);
        write(canvas, text, 208 - width / 2, y, SmallFont, Theme.text, Warn);
    }
}

void FishingGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    write(canvas, std::to_string(_rules.score()).c_str(), Middle, 17, SmallFont, Theme.text, Sky);
    const float left = _rules.secondsLeft();
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 8, 17, SmallFont,
          left <= LastSeconds ? Danger : Theme.secondary, Sky, lgfx::textdatum_t::middle_right);
    if (_rules.phase() == Phase::Waiting || _rules.phase() == Phase::Reeling) {
        write(canvas, (std::to_string(static_cast<int>(std::ceil(_rules.distance()))) + " m").c_str(), 8, 17, SmallFont,
              Theme.secondary, Sky, lgfx::textdatum_t::middle_left);
    }
}

void FishingGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawLake(canvas);
    drawLine(canvas);
    for (const auto& drop : _drops.items()) {
        if (drop.alive()) {
            gfx::fillSmoothCircle(canvas, rounded(drop.x), rounded(drop.y), std::max(1, rounded(drop.currentRadius())),
                                  drop.color);
        }
    }
    drawTop(canvas);
    if (_rules.phase() == Phase::Reeling) {
        drawTension(canvas);
    }
    if (_rules.phase() == Phase::Caught) {
        drawCatch(canvas);
    } else {
        drawMessage(canvas);
    }
}

void FishingGame::drawTitlePage(lgfx::LGFX_Sprite& canvas, int page)
{
    canvas.fillScreen(Theme.background);
    write(canvas, ("Album  " + std::to_string(_album.count()) + "/" + std::to_string(AllFish.size())).c_str(), Middle,
          20, HeaderFont, Theme.text, Theme.background);
    for (int index = 0; index < FishPerPage; ++index) {
        const auto fish   = static_cast<std::size_t>(page * FishPerPage + index);
        const int x       = 10 + index % 2 * 112;
        const int y       = 38 + index / 2 * 96;
        const auto& image = *Images[fish];
        const int size    = _album.size(fish);
        gfx::fillSmoothRoundRect(canvas, x, y, 108, 92, 16, Theme.surface);
        const int left = x + 54 - image.width / 2;
        if (size > 0) {
            gfx::drawImage(canvas, image, left, y + 3);
            write(canvas, (std::string(AllFish[fish].name) + " " + std::to_string(size)).c_str(), x + 54, y + 74,
                  TinyFont, Theme.text, Theme.surface);
        } else {
            drawOutline(canvas, image, left, y + 3);
            write(canvas, "?", x + 54, y + 74, TinyFont, Theme.secondary, Theme.surface);
        }
    }
    // More pages on this side.
    canvas.fillTriangle(24, 11, 24, 29, 14, 20, Theme.accent);
    if (page + 1 < titlePages()) {
        canvas.fillTriangle(216, 11, 216, 29, 226, 20, Theme.accent);
    }
}

void FishingGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 92;
    // Slowly back, then a quick flick forward.
    const float part = std::fmod(seconds / 1.9F, 1.0F);
    const float lean =
        part < 0.6F ? -22.0F * std::sin(part / 0.6F * 1.5708F) : -22.0F + 44.0F * std::min(1.0F, (part - 0.6F) * 9.0F);
    motion_game::drawDevice(canvas, Middle - 24, Y + 6, lean, Theme.text, Theme.surface);
    const auto screen = motion_game::around(lean, 4.0F, Middle - 24, Y + 6);
    gfx::fillSmoothCircle(canvas, screen.x, screen.y, 24, Lake);
    drawFloat(canvas, screen.x, screen.y, 1.5F);
    if (part > 0.62F) {
        for (int line = 0; line < 3; ++line) {
            const float angle = 58.0F + 16.0F * static_cast<float>(line);
            const auto from   = motion_game::around(angle, 88.0F, Middle - 24, Y + 6);
            const auto to     = motion_game::around(angle, 106.0F, Middle - 24, Y + 6);
            gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, 3.0F, Theme.accent);
        }
    }
}

}  // namespace gone_fishing
