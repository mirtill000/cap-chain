/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tug_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::drawDot;
using motion_game::shows;
using motion_game::write;

namespace {

constexpr int Middle         = 120;
constexpr int Size           = 240;
constexpr int StepsPerState  = 2;
constexpr float FirstPixels  = 16.0F;
constexpr float GrowingPower = 0.42F;
constexpr float GoSeconds    = 0.7F;
constexpr float NewsSeconds  = 1.6F;
constexpr int StarCell       = 74;
constexpr int StarRows       = Size / StarCell + 2;

constexpr std::uint32_t Space                 = 0x1B1838;
constexpr std::uint32_t Outside               = 0x6B2F55;
constexpr std::uint32_t Star                  = 0x5A548E;
constexpr std::uint32_t Dark                  = 0x0F0C26;
constexpr std::uint32_t White                 = 0xFFFFFF;
constexpr std::uint32_t Mine                  = 0x5B9BE8;
constexpr std::uint32_t MinePale              = 0xDCEBFF;
constexpr std::uint32_t MineLand              = 0x8FD3A0;
constexpr std::uint32_t Their                 = 0xE8705A;
constexpr std::uint32_t TheirLand             = 0xF4B45F;
constexpr std::uint32_t Gold                  = 0xF6C453;
constexpr std::uint32_t Alert                 = 0xFF8A80;
constexpr std::uint32_t Rock                  = 0x8C84B8;
constexpr std::uint32_t RockEdge              = 0xD9657A;
constexpr std::array<std::uint32_t, 6> Colors = {0xF6C453, 0xF29BAE, 0x7CC7B4, 0xF2A66B, 0xA9CF7F, 0xC9B3F2};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_32};

std::uint32_t scatter(int column, int row)
{
    auto value = static_cast<std::uint32_t>(column) * 374761393U + static_cast<std::uint32_t>(row) * 668265263U;
    value      = (value ^ (value >> 13U)) * 1274126177U;
    return value ^ (value >> 16U);
}

std::uint32_t mixed(std::uint32_t from, std::uint32_t to, float part)
{
    std::uint32_t color = 0;
    for (const unsigned shift : {16U, 8U, 0U}) {
        const auto one   = static_cast<float>(from >> shift & 0xFFU);
        const auto other = static_cast<float>(to >> shift & 0xFFU);
        color |= static_cast<std::uint32_t>(std::lround(one + (other - one) * part)) << shift;
    }
    return color;
}

// A planet with a face that looks where it goes. Angry when it can eat the other one, afraid when it can be eaten.
void drawPlanet(lgfx::LGFX_Sprite& canvas, float x, float y, float radius, const tug_of_worlds::Vector& speed,
                std::uint32_t sea, std::uint32_t land, int mood, float open)
{
    const float part = radius / 20.0F;
    drawDot(canvas, x, y, radius + 2.5F, White);
    drawDot(canvas, x, y, radius, sea);
    drawDot(canvas, x - 10.5F * part, y - 7.0F * part, 5.5F * part, land);
    drawDot(canvas, x + 9.0F * part, y + 10.0F * part, 5.0F * part, land);
    drawDot(canvas, x + 9.5F * part, y - 11.0F * part, 3.5F * part, land);
    const float pace   = std::max(40.0F, std::hypot(speed.x, speed.y));
    const float across = speed.x / pace * 3.0F;
    const float down   = speed.y / pace * 3.0F;
    for (const float side : {-6.0F, 6.0F}) {
        drawDot(canvas, x + (side + across) * part, y + (down - 1.0F) * part, (mood < 0 ? 5.0F : 4.2F) * part, White);
        drawDot(canvas, x + (side + across * 1.4F) * part, y + (down * 1.4F - 1.0F) * part, 2.1F * part, Dark);
        if (mood > 0) {
            // A frown.
            for (int step = 0; step < 4; ++step) {
                const float in = static_cast<float>(step) * 1.7F;
                drawDot(canvas, x + (side * 0.35F + (side > 0.0F ? in : -in) + across) * part,
                        y + (down - 4.0F - in * 0.55F) * part, 1.2F * part, Dark);
            }
        }
    }
    const float mouth = (open > 0.0F ? 2.0F + 3.5F * open : (mood < 0 ? 2.6F : 1.8F)) * part;
    drawDot(canvas, x + across * part, y + (9.0F + down) * part, mouth, Dark);
}

}  // namespace

namespace tug_of_worlds {

void TugGame::start(const duo::Round& round, std::uint32_t)
{
    _rules.start(round.seed, round.host);
    _dust.clear();
    _camera     = _rules.mine().place;
    _zoom       = FirstPixels / FirstRadius;
    _time       = 0.0F;
    _mouth_open = 0.0F;
    _go_left    = 0.0F;
    _news_left  = 0.0F;
    _steps      = 0;
    _row        = 0;
    _row_left   = 0.0F;
    _stronger   = 0;
}

void TugGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _mouth_open = std::max(0.0F, _mouth_open - Seconds * 5.0F);
    _go_left    = std::max(0.0F, _go_left - Seconds);
    _news_left  = std::max(0.0F, _news_left - Seconds);
    _row_left   = std::max(0.0F, _row_left - Seconds);
    if (_row_left <= 0.0F) {
        _row = 0;
    }
    _dust.step(Seconds, 0.0F, 2.0F);
    happen(_rules.step({controls.motion.tiltX(), controls.motion.tiltY()},
                       controls.ok || controls.previous || controls.next, Seconds));
    while (auto news = _rules.takeNews()) {
        line.send(std::move(*news));
    }
    if (++_steps % StepsPerState == 0) {
        if (auto state = _rules.state(); !state.empty()) {
            line.state(std::move(state));
        }
    }

    const auto& mine = _rules.mine();
    if (_rules.phase() == Phase::Ready) {
        _camera   = mine.place;
        _zoom     = FirstPixels / FirstRadius;
        _stronger = 0;
        return;
    }
    const float follow = std::min(1.0F, Seconds * 8.0F);
    _camera.x += (mine.place.x - _camera.x) * follow;
    _camera.y += (mine.place.y - _camera.y) * follow;
    const float goal = FirstPixels * std::pow(mine.radius / FirstRadius, GrowingPower) / mine.radius;
    _zoom += (goal - _zoom) * std::min(1.0F, Seconds * 1.5F);
    if (_rules.phase() == Phase::Playing) {
        const int now = _rules.canEatThem() ? 1 : (_rules.theyCanEat() ? -1 : 0);
        if (now != _stronger && now != 0) {
            _news_left = NewsSeconds;
            audio::play_effect(
                {EffectShape::Triangle, now > 0 ? 523.0F : 392.0F, now > 0 ? 1047.0F : 196.0F, 0.3F, 0.3F, 0.0F});
            duo::feel::pulse(0.5F);
        }
        _stronger = now;
    }
}

void TugGame::receive(const duo::Message& message, duo::Line&)
{
    happen(_rules.receive(message));
}

void TugGame::receiveState(const duo::Message& message)
{
    const auto before = _rules.phase();
    _rules.receiveState(message);
    if (before == Phase::Ready && _rules.phase() == Phase::Playing) {
        happen(Go);
    }
}

void TugGame::happen(std::uint16_t events)
{
    const auto& last  = _rules.lastBody();
    const auto& place = _rules.lastPlace();
    const auto color  = Colors[last.look % Colors.size()];
    if ((events & Go) != 0) {
        _go_left = GoSeconds;
        audio::play_effect({EffectShape::Triangle, 880.0F, 880.0F, 0.18F, 0.35F, 0.0F});
        duo::feel::pulse(0.5F);
    }
    if ((events & Ate) != 0) {
        _row             = std::min(_row + 1, 12);
        _row_left        = 1.5F;
        _mouth_open      = 1.0F;
        const float tone = 392.0F * std::pow(2.0F, static_cast<float>(_row) / 12.0F);
        audio::play_effect({EffectShape::Sine, tone, tone * 1.5F, 0.09F, 0.3F, 0.0F});
        _dust.burst(place.x, place.y, 6, 60.0F / _zoom, 0.5F, 4.0F, color, GetHAL().randomU32());
    }
    if ((events & Hit) != 0) {
        audio::play_effect({EffectShape::Noise, 900.0F, 200.0F, 0.35F, 0.4F, 0.0F});
        duo::feel::pulse(0.8F);
        const auto& mine = _rules.mine().place;
        _dust.burst(mine.x, mine.y, 12, 110.0F / _zoom, 0.7F, 6.0F, Mine, GetHAL().randomU32());
    }
    if ((events & (Dashed | TheyDash)) != 0) {
        const bool own  = (events & Dashed) != 0;
        const auto& who = own ? _rules.mine() : _rules.their();
        _dust.burst(who.place.x, who.place.y, 10, 50.0F / _zoom, 0.5F, 6.0F, own ? Mine : Their, GetHAL().randomU32());
        audio::play_effect({EffectShape::Noise, own ? 1800.0F : 1100.0F, 500.0F, 0.14F, 0.22F, 0.0F});
    }
    if ((events & Closing) != 0) {
        audio::play_effect({EffectShape::Square, 220.0F, 220.0F, 0.12F, 0.2F, 0.0F});
        audio::play_effect({EffectShape::Square, 220.0F, 220.0F, 0.12F, 0.2F, 0.25F});
    }
    if ((events & (Won | Lost)) != 0) {
        const bool good = (events & Won) != 0;
        if (_rules.eaten()) {
            const auto& gone = good ? _rules.their() : _rules.mine();
            _dust.burst(gone.place.x, gone.place.y, 24, 130.0F / _zoom, 1.1F, 8.0F, good ? Their : Mine,
                        GetHAL().randomU32());
        }
        if (good) {
            _mouth_open = 1.0F;
            audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.08F, 0.3F, 0.0F});
            audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.18F, 0.3F, 0.09F});
        } else {
            audio::play_effect({EffectShape::Triangle, 440.0F, 110.0F, 0.6F, 0.35F, 0.0F});
        }
        duo::feel::pulse(1.0F);
    }
}

/* --------------------------------- Drawing -------------------------------- */

Vector TugGame::seen(const Vector& place) const
{
    return {Middle + (place.x - _camera.x) * _zoom, Middle + (place.y - _camera.y) * _zoom};
}

// The space is larger than the screen and its center can be far out of it: row by row, only what is seen.
void TugGame::drawSpace(lgfx::LGFX_Sprite& canvas) const
{
    constexpr float Edge = 3.0F;
    const Vector center  = seen({0.0F, 0.0F});
    const float space    = _rules.space() * _zoom;
    const auto half      = [](float radius, float down) {
        return std::abs(down) < radius ? std::sqrt(radius * radius - down * down) : -1.0F;
    };
    const auto column = [](float x) { return static_cast<int>(std::clamp(x, 0.0F, static_cast<float>(Size))); };
    canvas.fillScreen(Outside);
    for (int y = 0; y < Size; ++y) {
        const float down  = static_cast<float>(y) - center.y;
        const float outer = half(space + Edge + 0.5F, down);
        if (outer < 0.0F) {
            continue;
        }
        const float inner = half(space - 0.5F, down);
        const int first   = column(std::ceil(center.x - outer));
        const int last    = column(std::floor(center.x + outer) + 1.0F);
        const int from    = inner < 0.0F ? last : column(std::ceil(center.x - inner));
        const int to      = inner < 0.0F ? last : std::max(from, column(std::floor(center.x + inner) + 1.0F));
        if (to > from) {
            canvas.fillRect(from, y, to - from, 1, Space);
        }
        const auto border = [&](int begin, int end) {
            for (int x = begin; x < end; ++x) {
                const float away = std::hypot(static_cast<float>(x) - center.x, down);
                const float in   = std::clamp(away - space + 0.5F, 0.0F, 1.0F);
                const float out  = std::clamp(away - space - Edge + 0.5F, 0.0F, 1.0F);
                canvas.drawPixel(x, y, out > 0.0F ? mixed(Alert, Outside, out) : mixed(Space, Alert, in));
            }
        };
        border(first, from);
        border(to, last);
    }

    // Far away: they move less than the worlds.
    const float sky_x = _camera.x * _zoom * 0.4F;
    const float sky_y = _camera.y * _zoom * 0.4F;
    const int across  = static_cast<int>(std::floor(sky_x / StarCell));
    const int row     = static_cast<int>(std::floor(sky_y / StarCell));
    for (int place = 0; place < StarRows * StarRows; ++place) {
        const int at_column = across + place % StarRows;
        const int at_row    = row + place / StarRows;
        const auto kind     = scatter(at_column, at_row);
        const float x       = static_cast<float>(at_column * StarCell + static_cast<int>(kind % 64U)) - sky_x;
        const float y       = static_cast<float>(at_row * StarCell + static_cast<int>((kind >> 8U) % 64U)) - sky_y;
        if (std::hypot(x - center.x, y - center.y) < space - 4.0F) {
            drawDot(canvas, x, y, 1.0F + static_cast<float>(kind >> 20U & 1U), Star);
        }
    }
}

void TugGame::drawBodies(lgfx::LGFX_Sprite& canvas) const
{
    for (const bool large : {false, true}) {
        for (const auto& body : _rules.bodies()) {
            const float grown = _rules.grown(body);
            if (_rules.edible(body) == large || grown <= 0.0F) {
                continue;
            }
            const Vector at    = seen(_rules.placeOf(body));
            const float radius = body.radius * _zoom * grown;
            if (!shows(at.x, at.y, radius + 4.0F)) {
                continue;
            }
            if (large) {
                // Gray with a red edge: not yet.
                drawDot(canvas, at.x, at.y, radius + 2.5F, RockEdge);
                drawDot(canvas, at.x, at.y, radius, Rock);
                drawDot(canvas, at.x - radius * 0.4F, at.y - radius * 0.35F, radius * 0.22F, Star);
                drawDot(canvas, at.x + radius * 0.35F, at.y + radius * 0.3F, radius * 0.27F, Star);
                continue;
            }
            drawDot(canvas, at.x, at.y, std::max(1.5F, radius), Colors[body.look % Colors.size()]);
            if (radius > 7.0F) {
                for (const float side : {-0.35F, 0.35F}) {
                    drawDot(canvas, at.x + side * radius, at.y - radius * 0.1F, radius * 0.13F, Dark);
                }
            }
        }
    }
}

// Where the other one is, when it is out of the screen. Red when it can eat this one.
void TugGame::drawArrow(lgfx::LGFX_Sprite& canvas) const
{
    const auto& their = _rules.their();
    const Vector at   = seen(their.place);
    if (shows(at.x, at.y, -their.radius * _zoom * 0.3F)) {
        return;
    }
    const float across = at.x - Middle;
    const float down   = at.y - Middle;
    const float away   = std::max(1.0F, std::hypot(across, down));
    const Vector way   = {across / away, down / away};
    // Along the edges, under the points.
    constexpr float Aside = 94.0F;
    constexpr float Above = 66.0F;
    const float ratio     = std::min(Aside / std::max(0.001F, std::abs(way.x)),
                                     (way.y < 0.0F ? Above : Aside) / std::max(0.001F, std::abs(way.y)));
    const float x         = Middle + way.x * ratio;
    const float y         = Middle + way.y * ratio;
    // As large as the other one is, beside this one.
    const float size = std::clamp(9.0F * their.radius / _rules.mine().radius, 6.0F, 15.0F);
    const auto point = [&](float ahead, float aside, int& to_x, int& to_y) {
        to_x = static_cast<int>(std::lround(x + way.x * ahead - way.y * aside));
        to_y = static_cast<int>(std::lround(y + way.y * ahead + way.x * aside));
    };
    int tip_x = 0, tip_y = 0, one_x = 0, one_y = 0, other_x = 0, other_y = 0;
    point(size + 10.0F, 0.0F, tip_x, tip_y);
    point(size * 0.5F, size * 0.85F, one_x, one_y);
    point(size * 0.5F, -size * 0.85F, other_x, other_y);
    canvas.fillTriangle(tip_x, tip_y, one_x, one_y, other_x, other_y, Their);
    drawDot(canvas, x, y, size + 1.5F, White);
    drawDot(canvas, x, y, size, Their);
}

void TugGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    const int left = static_cast<int>(std::ceil(_rules.secondsLeft()));
    gfx::fillSmoothRoundRect(canvas, Middle - 62, 4, 124, 26, 13, Theme.surface);
    write(canvas, std::to_string(left).c_str(), Middle, 17, SmallFont, left <= 10 ? Their : Theme.text, Theme.surface);
    for (int index = 0; index < PointsToWin; ++index) {
        const auto aside = 30.0F + static_cast<float>(index) * 16.0F;
        drawDot(canvas, Middle - aside, 17.0F, 5.0F, index < _rules.points() ? Mine : Theme.background);
        drawDot(canvas, Middle + aside, 17.0F, 5.0F, index < _rules.theirPoints() ? Their : Theme.background);
    }
}

void TugGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawSpace(canvas);
    drawBodies(canvas);
    for (const auto& item : _dust.items()) {
        if (item.alive()) {
            const Vector at = seen({item.x, item.y});
            drawDot(canvas, at.x, at.y, std::max(1.0F, item.currentRadius()), item.color);
        }
    }

    const bool decided = _rules.phase() == Phase::Decided;
    // Pale and not hidden after a hit: it must not be lost among the worlds.
    const bool pale   = _rules.hurt() && static_cast<int>(_time * 10.0F) % 2 == 0;
    const auto planet = [&](const Planet& who, bool own) {
        // The one that was eaten goes away quickly.
        const bool gone  = decided && _rules.eaten() && _rules.boutWon() != own;
        const float part = gone ? std::max(0.0F, 1.0F - _rules.seconds() * 4.0F) : 1.0F;
        const Vector at  = seen(who.place);
        const float size = who.radius * _zoom * part;
        if (size < 2.0F || !shows(at.x, at.y, size + 4.0F)) {
            return;
        }
        const int stronger = _rules.canEatThem() ? 1 : (_rules.theyCanEat() ? -1 : 0);
        drawPlanet(canvas, at.x, at.y, size, who.speed, own ? (pale ? MinePale : Mine) : Their,
                   own ? MineLand : TheirLand, own ? stronger : -stronger, own ? _mouth_open : 0.0F);
    };
    // The larger one in front.
    const bool mine_last = _rules.mine().radius >= _rules.their().radius;
    for (const bool own : {!mine_last, mine_last}) {
        planet(own ? _rules.mine() : _rules.their(), own);
    }
    if (_rules.phase() == Phase::Playing || _rules.phase() == Phase::Ready) {
        drawArrow(canvas);
    }
    drawTop(canvas);

    const char* text    = nullptr;
    std::uint32_t color = Theme.text;
    if (_rules.phase() == Phase::Ready) {
        text = "Ready";
    } else if (_go_left > 0.0F) {
        text = "Go!";
    } else if (decided) {
        text  = _rules.boutWon() ? (_rules.eaten() ? "Yum!" : "Larger!") : (_rules.eaten() ? "Eaten!" : "Smaller!");
        color = _rules.boutWon() ? 0x2F66A8U : 0xB0432FU;
    }
    if (text != nullptr) {
        gfx::fillSmoothRoundRect(canvas, Middle - 74, 158, 148, 46, 23, White);
        write(canvas, text, Middle, 181, TitleFont, color, White);
    } else if (_news_left > 0.0F) {
        const bool good = _stronger > 0;
        gfx::fillSmoothRoundRect(canvas, Middle - 102, 202, 204, 32, 16, good ? Gold : Their);
        write(canvas, good ? "You can eat them!" : "Run away!", Middle, 218, HeaderFont, good ? Theme.text : White,
              good ? Gold : Their);
    }
}

void TugGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr float Y = 76.0F;
    drawDot(canvas, Middle, Y, 72.0F, Space);
    // It eats two, and then it is the larger one. A button is a dash.
    const float time = std::fmod(seconds, 4.0F);
    const float size = 13.0F + (time > 0.9F ? 5.0F : 0.0F) + (time > 1.8F ? 6.0F : 0.0F);
    const float x    = Middle - 44.0F + std::min(time, 1.8F) * 20.0F + std::max(0.0F, time - 2.4F) * 34.0F;
    if (time < 0.9F) {
        drawDot(canvas, Middle - 20.0F, Y, 6.0F, Colors[0]);
    }
    if (time < 1.8F) {
        drawDot(canvas, Middle + 2.0F, Y + 2.0F, 8.0F, Colors[2]);
    }
    if (time < 3.2F) {
        drawPlanet(canvas, Middle + 42.0F, Y, 16.0F, {time > 2.4F ? 40.0F : -40.0F, 0.0F}, Their, TheirLand,
                   size > 18.0F ? -1 : 1, 0.0F);
    }
    drawPlanet(canvas, std::min(x, Middle + 24.0F), Y, size, {60.0F, 0.0F}, Mine, MineLand, size > 18.0F ? 1 : 0,
               std::fmod(time, 0.9F) > 0.65F && time < 3.4F ? 1.0F : 0.0F);
    write(canvas, "Any button: dash", Middle, 166, SmallFont, Theme.secondary, Theme.background);
}

}  // namespace tug_of_worlds
