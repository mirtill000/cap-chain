/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pilot_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::drawDot;
using motion_game::write;

namespace {

constexpr int Middle        = 120;
constexpr int StepsPerState = 3;
// Pixels for each unit of the rules. The chart is as large as the screen: what is not the sea goes in the corners.
constexpr float ChartZoom = 0.9F;
// The light of the other one shows all that it reaches.
constexpr float CabinZoom   = 1.6F;
constexpr int CabinEdge     = 6;
constexpr float NewsSeconds = 1.4F;
constexpr int SpeckCell     = 52;
constexpr int SpeckSize     = 44;

constexpr std::uint32_t Sea      = 0x9CD3DB;
constexpr std::uint32_t Shallow  = 0xB5E0E4;
constexpr std::uint32_t Land     = 0xE9D9AE;
constexpr std::uint32_t Ink      = 0x22504A;
constexpr std::uint32_t Dark     = 0x0C2A38;
constexpr std::uint32_t Lit      = 0x2F7386;
constexpr std::uint32_t Speck    = 0x2B5C6E;
constexpr std::uint32_t Alert    = 0xE4584F;
constexpr std::uint32_t MineBody = 0x3D4650;
constexpr std::uint32_t Body     = 0xF6C453;
constexpr std::uint32_t BodyDark = 0xC98A2B;
constexpr std::uint32_t Wood     = 0xB9743F;
constexpr std::uint32_t Gold     = 0xFFD36B;
constexpr std::uint32_t Good     = 0x4FB58C;
constexpr std::uint32_t Off      = 0xD8E6E2;
constexpr std::uint32_t Written  = 0x4E8F9C;
constexpr std::uint32_t Closed   = 0x8FB3AD;
constexpr std::uint32_t White    = 0xFFFFFF;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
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

std::uint32_t scatter(int column, int row)
{
    auto value = static_cast<std::uint32_t>(column) * 374761393U + static_cast<std::uint32_t>(row) * 668265263U;
    value      = (value ^ (value >> 13U)) * 1274126177U;
    return value ^ (value >> 16U);
}

std::string clock(float seconds)
{
    const int whole       = static_cast<int>(std::ceil(seconds));
    const std::string end = std::to_string(whole % 60);
    return std::to_string(whole / 60) + (end.size() < 2 ? ":0" : ":") + end;
}

// From above.
void drawSubmarine(lgfx::LGFX_Sprite& canvas, float x, float y, float heading, float size)
{
    const float ahead = std::cos(heading) * size;
    const float aside = std::sin(heading) * size;
    for (const float part : {-0.85F, -0.45F, 0.0F, 0.45F, 0.85F}) {
        drawDot(canvas, x + ahead * part, y + aside * part, size * (part < -0.8F ? 0.5F : 0.66F), BodyDark);
    }
    for (const float part : {-0.45F, 0.0F, 0.45F, 0.85F}) {
        drawDot(canvas, x + ahead * part, y + aside * part, size * 0.48F, Body);
    }
    drawDot(canvas, x + ahead * 0.5F, y + aside * 0.5F, size * 0.26F, White);
}

void drawMine(lgfx::LGFX_Sprite& canvas, float x, float y, float radius)
{
    for (int horn = 0; horn < 8; ++horn) {
        const float angle = 0.7853982F * static_cast<float>(horn) + 0.3927F;
        drawDot(canvas, x + std::cos(angle) * radius, y + std::sin(angle) * radius, radius * 0.24F, Alert);
    }
    drawDot(canvas, x, y, radius * 0.86F, MineBody);
    drawDot(canvas, x - radius * 0.28F, y - radius * 0.28F, radius * 0.2F, White);
}

void drawChest(lgfx::LGFX_Sprite& canvas, float x, float y, float size)
{
    const int width  = rounded(size * 2.0F);
    const int height = rounded(size * 1.5F);
    const int left   = rounded(x - size);
    const int top    = rounded(y - size * 0.75F);
    gfx::fillSmoothRoundRect(canvas, left, top, width, height, std::max(2, rounded(size * 0.35F)), Wood);
    canvas.fillRect(left, top + height / 2 - 1, width, 2, Gold);
    drawDot(canvas, x, y, size * 0.3F, Gold);
}

void drawFlag(lgfx::LGFX_Sprite& canvas, float x, float y, std::uint32_t color)
{
    const int left = rounded(x) - 4;
    const int top  = rounded(y) - 11;
    canvas.fillRoundRect(left, top, 3, 20, 1, Ink);
    canvas.fillTriangle(left + 3, top, left + 15, top + 5, left + 3, top + 11, color);
}

}  // namespace

namespace blind_pilot {

void PilotGame::prepare(const duo::Round& round)
{
    _steers = round.first();
    _level  = _arrived;
}

void PilotGame::start(const duo::Round& round, std::uint32_t)
{
    _rules.start(round.seed, _level, _steers);
    _sparks.clear();
    _steps     = 0;
    _time      = 0.0F;
    _beep      = 0.0F;
    _heading   = -1.5708F;
    _news      = nullptr;
    _news_left = 0.0F;
}

void PilotGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _time += Seconds;
    _news_left = std::max(0.0F, _news_left - Seconds);
    _sparks.step(Seconds, 0.0F, 2.0F);
    happen(_rules.step({controls.motion.tiltX(), controls.motion.tiltY()}, Seconds));
    if (!_steers && (controls.ok || controls.previous || controls.next)) {
        const auto events = _rules.flare();
        happen(events);
        if (events == 0) {
            audio::play_ui_sfx(audio::UiSfx::Boundary);
        }
    }
    const auto& speed = _rules.speed();
    if (std::hypot(speed.x, speed.y) > 4.0F) {
        const float turn = std::remainder(std::atan2(speed.y, speed.x) - _heading, 6.2831853F);
        _heading += turn * std::min(1.0F, Seconds * 6.0F);
    }
    // Only who steers hears that something is near: the other one sees it.
    if (const float danger = _rules.danger(); _steers && danger > 0.0F && !_rules.over()) {
        _beep -= Seconds;
        if (_beep <= 0.0F) {
            _beep = 0.75F - 0.62F * danger;
            audio::play_effect({EffectShape::Triangle, 700.0F + 500.0F * danger, 700.0F + 500.0F * danger, 0.04F,
                                0.15F + 0.2F * danger, 0.0F});
            duo::feel::pulse(0.1F + 0.3F * danger);
        }
    } else {
        _beep = 0.0F;
    }
    if (auto news = _rules.takeNews()) {
        line.send(std::move(*news));
    }
    if (++_steps % StepsPerState == 0) {
        if (auto state = _rules.state(); !state.empty()) {
            line.state(std::move(state));
        }
    }
}

void PilotGame::receive(const duo::Message& message, duo::Line&)
{
    happen(_rules.receive(message));
}

void PilotGame::receiveState(const duo::Message& message)
{
    _rules.receiveState(message);
}

void PilotGame::happen(std::uint8_t events)
{
    const auto tell = [this](const char* text, bool bad) {
        _news      = text;
        _bad_news  = bad;
        _news_left = NewsSeconds;
    };
    if ((events & Exploded) != 0) {
        tell("A mine!", true);
        const auto& place = _rules.place();
        _sparks.burst(place.x, place.y, 16, 70.0F, 0.8F, 6.0F, Alert, GetHAL().randomU32());
        audio::play_effect({EffectShape::Noise, 800.0F, 100.0F, 0.6F, 0.5F, 0.0F});
        duo::feel::pulse(1.0F);
    }
    if ((events & Opened) != 0) {
        tell("Now to the port", false);
        audio::play_effect({EffectShape::Triangle, 784.0F, 784.0F, 0.1F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 1175.0F, 1175.0F, 0.2F, 0.3F, 0.1F});
    } else if ((events & Taken) != 0) {
        tell("A chest!", false);
        audio::play_effect({EffectShape::Triangle, 659.0F, 988.0F, 0.18F, 0.3F, 0.0F});
        duo::feel::pulse(0.4F);
    }
    if ((events & Edge) != 0) {
        tell("Too far out", true);
        audio::play_effect({EffectShape::Noise, 400.0F, 200.0F, 0.12F, 0.25F, 0.0F});
        duo::feel::pulse(0.3F);
    }
    if ((events & Flared) != 0) {
        audio::play_effect({EffectShape::Sine, 400.0F, 1600.0F, 0.35F, 0.3F, 0.0F});
    }
    if ((events & Arrived) != 0) {
        ++_arrived;
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.1F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.3F, 0.3F, 0.11F});
    }
}

std::string PilotGame::result() const
{
    return _rules.arrived() ? clock(_rules.secondsLeft()) : std::to_string(_rules.chestsTaken()) + " of 3";
}

std::string PilotGame::summary() const
{
    if (_rules.arrived()) {
        return "In port, level " + std::to_string(_level + 1);
    }
    return _rules.hull() == 0 ? "The submarine sank" : "Time is up";
}

/* --------------------------------- Drawing -------------------------------- */

void PilotGame::drawNews(lgfx::LGFX_Sprite& canvas, int y) const
{
    if (_news_left > 0.0F && _news != nullptr) {
        gfx::fillSmoothRoundRect(canvas, Middle - 92, y - 17, 184, 34, 17, White);
        write(canvas, _news, Middle, y, HeaderFont, _bad_news ? Alert : Ink, White);
    }
}

void PilotGame::drawCabin(lgfx::LGFX_Sprite& canvas) const
{
    const float flare  = std::min(1.0F, _rules.flareLeft() / 0.4F);
    const float danger = _rules.danger();
    const auto water   = mixed(Dark, Lit, flare);
    canvas.fillScreen(mixed(Theme.background, Alert, danger));
    gfx::fillSmoothRoundRect(canvas, CabinEdge, CabinEdge, 240 - 2 * CabinEdge, 240 - 2 * CabinEdge, 28, water);
    const auto& place = _rules.place();
    // What floats in the water tells how it moves, and nothing else.
    const float left = place.x * CabinZoom;
    const float top  = place.y * CabinZoom;
    for (int row = -4; row <= 4; ++row) {
        for (int column = -4; column <= 4; ++column) {
            const int at_column      = static_cast<int>(std::floor(left / SpeckCell)) + column;
            const int at_row         = static_cast<int>(std::floor(top / SpeckCell)) + row;
            const std::uint32_t kind = scatter(at_column, at_row);
            const float x = static_cast<float>(at_column * SpeckCell + static_cast<int>(kind % SpeckSize)) - left;
            const float y = static_cast<float>(at_row * SpeckCell + static_cast<int>((kind >> 8U) % SpeckSize)) - top;
            if (std::abs(x) < 110.0F && std::abs(y) < 110.0F) {
                drawDot(canvas, Middle + x, Middle + y, 1.5F + static_cast<float>(kind >> 16U & 1U), Speck);
            }
        }
    }
    // On the water, under everything that is in it.
    const bool last = _rules.secondsLeft() <= 10.0F;
    write(canvas, clock(_rules.secondsLeft()).c_str(), Middle, 27, TitleFont, last ? 0xFF9A8F : White, water);
    for (int plate = 0; plate < HullPlates; ++plate) {
        gfx::fillSmoothRoundRect(canvas, Middle - 39 + plate * 27, 45, 23, 9, 4, plate < _rules.hull() ? Good : Speck);
    }
    for (int chest = 0; chest < Chests; ++chest) {
        const float x = Middle + static_cast<float>(chest - 1) * 30.0F;
        if (chest < _rules.chestsTaken()) {
            drawChest(canvas, x, 214.0F, 10.0F);
        } else {
            drawDot(canvas, x, 214.0F, 4.0F, Speck);
        }
    }
    const auto seen = [&](const Vector& thing, float radius) {
        const Vector from = {(thing.x - place.x) * CabinZoom, (thing.y - place.y) * CabinZoom};
        const float reach = static_cast<float>(Middle - CabinEdge) - radius;
        return std::abs(from.x) < reach && std::abs(from.y) < reach
                   ? std::optional<Vector>({Middle + from.x, Middle + from.y})
                   : std::nullopt;
    };
    if (_rules.flareLeft() > 0.0F) {
        for (std::size_t index = 0; index < _rules.mines().size(); ++index) {
            const auto at = seen(_rules.placeOf(_rules.mines()[index]), 14.0F);
            if (at && !_rules.exploded(index)) {
                drawMine(canvas, at->x, at->y, MineRadius * CabinZoom);
            }
        }
        for (std::size_t index = 0; index < _rules.chests().size(); ++index) {
            if (const auto at = seen(_rules.chests()[index], 14.0F); at && !_rules.taken(index)) {
                drawChest(canvas, at->x, at->y, 13.0F);
            }
        }
    }
    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            if (const auto at = seen({spark.x, spark.y}, 6.0F)) {
                drawDot(canvas, at->x, at->y, std::max(1.0F, spark.currentRadius() * 1.4F), spark.color);
            }
        }
    }
    if (!_rules.stunned() || static_cast<int>(_time * 10.0F) % 2 == 0) {
        drawSubmarine(canvas, Middle, Middle, _heading, SubRadius * CabinZoom);
    }
    drawNews(canvas, 185);
}

void PilotGame::drawChart(lgfx::LGFX_Sprite& canvas) const
{
    const auto at = [](const Vector& place) {
        return Vector{Middle + place.x * ChartZoom, Middle + place.y * ChartZoom};
    };
    canvas.fillScreen(Theme.background);
    drawDot(canvas, Middle, Middle, SeaRadius * ChartZoom + 2.0F, Land);
    drawDot(canvas, Middle, Middle, SeaRadius * ChartZoom - 2.0F, Shallow);
    drawDot(canvas, Middle, Middle, 84.0F, Sea);
    // On the water, under everything else: nothing of the chart is hidden.
    write(canvas, clock(_rules.secondsLeft()).c_str(), Middle, Middle, TitleFont,
          _rules.secondsLeft() <= 10.0F ? Alert : Written, Sea);
    const Vector port = at(_rules.port());
    drawDot(canvas, port.x, port.y, PortRadius * ChartZoom, _rules.open() ? White : Shallow);
    drawFlag(canvas, port.x, port.y, _rules.open() ? Good : Closed);
    for (std::size_t index = 0; index < _rules.chests().size(); ++index) {
        if (!_rules.taken(index)) {
            const Vector place = at(_rules.chests()[index]);
            drawChest(canvas, place.x, place.y, ChestRadius * ChartZoom);
        }
    }
    for (std::size_t index = 0; index < _rules.mines().size(); ++index) {
        if (!_rules.exploded(index)) {
            const Vector place = at(_rules.placeOf(_rules.mines()[index]));
            drawMine(canvas, place.x, place.y, MineRadius * ChartZoom);
        }
    }
    const Vector sub = at(_rules.place());
    if (_rules.flareLeft() > 0.0F) {
        for (int dot = 0; dot < 40; ++dot) {
            const float angle = 0.1570796F * static_cast<float>(dot);
            drawDot(canvas, sub.x + std::cos(angle) * FlareReach * ChartZoom,
                    sub.y + std::sin(angle) * FlareReach * ChartZoom, 1.5F, White);
        }
    }
    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            const Vector place = at({spark.x, spark.y});
            drawDot(canvas, place.x, place.y, std::max(1.0F, spark.currentRadius()), spark.color);
        }
    }
    if (!_rules.stunned() || static_cast<int>(_time * 10.0F) % 2 == 0) {
        drawSubmarine(canvas, sub.x, sub.y, _heading, SubRadius * ChartZoom + 2.0F);
    }

    // In the corners: the hull on the left, the lights still to use on the right.
    constexpr motion_game::Point Corner[HullPlates] = {{10, 26}, {10, 10}, {26, 10}};
    for (int plate = 0; plate < HullPlates; ++plate) {
        gfx::fillSmoothCircle(canvas, Corner[plate].x, Corner[plate].y, 6, plate < _rules.hull() ? Good : Off);
    }
    for (int flare = 0; flare < Flares; ++flare) {
        gfx::fillSmoothCircle(canvas, 230 - flare * 16, 10, 6, flare < _rules.flares() ? Body : Off);
    }
    // Away from the submarine.
    drawNews(canvas, _rules.place().y > 0.0F ? 46 : 194);
}

void PilotGame::draw(lgfx::LGFX_Sprite& canvas)
{
    _steers ? drawCabin(canvas) : drawChart(canvas);
}

void PilotGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr float Y  = 90.0F;
    const float moving = std::sin(seconds * 1.6F);
    drawDot(canvas, Middle, Y, 70.0F, Land);
    drawDot(canvas, Middle, Y, 66.0F, _steers ? Dark : Sea);
    const float x = static_cast<float>(Middle) + moving * 22.0F;
    if (!_steers) {
        drawMine(canvas, Middle - 38.0F, Y - 26.0F, 9.0F);
        drawMine(canvas, Middle + 40.0F, Y + 18.0F, 9.0F);
        drawMine(canvas, Middle - 6.0F, Y + 40.0F, 9.0F);
        drawChest(canvas, Middle + 22.0F, Y - 38.0F, 10.0F);
    } else {
        for (int speck = 0; speck < 14; ++speck) {
            const std::uint32_t kind = scatter(speck, 3);
            const float angle        = static_cast<float>(kind % 628U) / 100.0F;
            const float away         = 20.0F + static_cast<float>(kind >> 12U) / 4096.0F / 256.0F * 38.0F;
            drawDot(canvas, Middle + std::cos(angle) * away, Y + std::sin(angle) * away, 1.8F, Speck);
        }
        write(canvas, "?", Middle, rounded(Y) - 38, TitleFont, White, Dark);
    }
    drawSubmarine(canvas, x, Y + 2.0F, moving > 0.0F ? 0.25F : 2.9F, 15.0F);
}

}  // namespace blind_pilot
