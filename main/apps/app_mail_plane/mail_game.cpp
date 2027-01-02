/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "mail_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr float LastSeconds = 10.0F;

constexpr std::uint32_t Sea     = 0x93D0E0;
constexpr std::uint32_t Shallow = 0xB4E1E9;
constexpr std::uint32_t Sand    = 0xF6E3B4;
constexpr std::uint32_t Grass   = 0xBCDD9C;
constexpr std::uint32_t Garden  = 0xA6CF86;
constexpr std::uint32_t Leaves  = 0x7FB77A;
constexpr std::uint32_t Path    = 0xEAD9A9;
constexpr std::uint32_t White   = 0xFFFFFF;
constexpr std::uint32_t Dark    = 0x2E5B73;
constexpr std::uint32_t Shadow  = 0x86AE80;
constexpr std::uint32_t Wings   = 0xF6C453;
constexpr std::uint32_t Box     = 0xD8A877;
constexpr std::uint32_t BoxTape = 0xA87748;
constexpr std::uint32_t Chute   = 0xF29BAE;
constexpr std::uint32_t Danger  = 0xE0566A;
// The plane of the best flight, as if the island were seen through it.
constexpr std::uint32_t GhostWings                                       = 0xE3EBE6;
constexpr std::uint32_t GhostBody                                        = 0xF2F6F4;
constexpr std::uint32_t GhostEdge                                        = 0x9DB7BF;
constexpr std::uint32_t SockLine                                         = 0xE9697B;
constexpr std::array<std::uint32_t, mail_plane::Rules::HouseCount> Roofs = {0xE9857B, 0x8FA9DC, 0xF2A66B, 0xB79BE0,
                                                                            0xE58FB0, 0x7FC0C9, 0xD6A25E};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

// From above. Degrees clockwise, 0 goes up.
void drawPlane(lgfx::LGFX_Sprite& canvas, float x, float y, float degrees, float bank, float size, float turn,
               std::uint32_t wings = Wings, std::uint32_t body = White, std::uint32_t edge = Dark)
{
    const float sine   = std::sin(degrees * Radians) * size;
    const float cosine = std::cos(degrees * Radians) * size;
    const auto line    = [&](float x1, float y1, float x2, float y2, float radius, std::uint32_t color) {
        gfx::drawWideLine(canvas, rounded(x + x1 * cosine - y1 * sine), rounded(y + x1 * sine + y1 * cosine),
                             rounded(x + x2 * cosine - y2 * sine), rounded(y + x2 * sine + y2 * cosine), radius * size,
                             color);
    };
    // The lower wing looks shorter.
    const float left  = -16.0F * (1.0F - 0.25F * std::max(0.0F, -bank));
    const float right = 16.0F * (1.0F - 0.25F * std::max(0.0F, bank));
    line(left, -2.0F, right, -2.0F, 5.0F, edge);
    line(0.0F, -11.0F, 0.0F, 12.0F, 4.5F, edge);
    line(-6.0F, 12.0F, 6.0F, 12.0F, 3.5F, edge);
    line(left, -2.0F, right, -2.0F, 2.8F, wings);
    line(-6.0F, 12.0F, 6.0F, 12.0F, 1.5F, wings);
    line(0.0F, -11.0F, 0.0F, 12.0F, 2.4F, body);
    const float blade = 7.0F * std::cos(turn);
    line(-blade, -15.0F, blade, -15.0F, 1.0F, edge);
}

void drawHouse(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t roof)
{
    gfx::fillSmoothRoundRect(canvas, x - 13, y - 10, 26, 21, 5, Dark);
    gfx::fillSmoothRoundRect(canvas, x - 11, y - 8, 22, 17, 3, roof);
    gfx::drawWideLine(canvas, x - 10, y, x + 10, y, 1.0F, White);
    canvas.fillRect(x + 4, y - 6, 4, 4, Dark);
}

void drawParcel(lgfx::LGFX_Sprite& canvas, int x, int y, int half)
{
    gfx::fillSmoothRoundRect(canvas, x - half - 1, y - half - 1, half * 2 + 3, half * 2 + 3, 2, Dark);
    canvas.fillRect(x - half, y - half, half * 2 + 1, half * 2 + 1, Box);
    canvas.fillRect(x - half / 3, y - half, half / 3 * 2 + 1, half * 2 + 1, BoxTape);
}

}  // namespace

namespace mail_plane {

MailGame::MailGame() : GhostGame("MAIL", Theme, 0.125F), _island(motion_game::createSprite(ScreenSize, ScreenSize))
{
}

MailGame::~MailGame() = default;

void MailGame::start()
{
    _time         = 0.0F;
    _engine_pause = 0.0F;
    _show_points  = 0.0F;
    _wasted       = false;
    _puffs.clear();
    _rules.start(beginFlight(GetHAL().randomU32()));
    if (_island != nullptr) {
        drawIsland(*_island);
    }
}

void MailGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _engine_pause = std::max(0.0F, _engine_pause - Seconds);
    _show_points  = std::max(0.0F, _show_points - Seconds);
    _puffs.step(Seconds, 0.0F, 2.0F);
    // The far side down goes faster.
    showEvents(_rules.step(controls.motion.tiltX(), -controls.motion.tiltY(), controls.okTapped, Seconds));
    follow({_rules.plane().x, _rules.plane().y, 0.0F, _rules.heading(), _rules.score()});
    if (_engine_pause <= 0.0F) {
        _engine_pause    = 0.12F;
        const float tone = 98.0F - 14.0F * std::clamp(controls.motion.tiltY(), -1.0F, 1.0F);
        audio::play_effect({audio::EffectShape::Triangle, tone, tone, 0.15F, 0.1F, 0.0F});
    }
}

void MailGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    const Vector& last = _rules.lastPlace();
    if ((events & Dropped) != 0) {
        audio::play_effect({EffectShape::Sine, 700.0F, 350.0F, 0.25F, 0.25F, 0.0F});
    }
    if ((events & (OnRoof | InGarden)) != 0) {
        const bool roof  = (events & OnRoof) != 0;
        _show_points     = 1.1F;
        _wasted          = false;
        const float tone = 587.0F * std::pow(2.0F, static_cast<float>(_rules.row()) * 2.0F / 12.0F);
        audio::play_effect({EffectShape::Sine, tone, tone, 0.09F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, tone * 1.335F, tone * 1.335F, roof ? 0.25F : 0.1F, 0.3F, 0.1F});
        _puffs.burst(last.x, last.y, roof ? 12 : 6, 60.0F, 0.6F, 4.0F, roof ? Wings : White, GetHAL().randomU32());
    }
    if ((events & Wasted) != 0) {
        _show_points = 1.1F;
        _wasted      = true;
        audio::play_effect({EffectShape::Triangle, 262.0F, 196.0F, 0.2F, 0.25F, 0.0F});
        _puffs.burst(last.x, last.y, 7, 45.0F, 0.6F, 4.0F, White, GetHAL().randomU32());
    }
    if ((events & Late) != 0) {
        audio::play_effect({EffectShape::Triangle, 330.0F, 165.0F, 0.35F, 0.25F, 0.0F});
    }
    if ((events & NewOrder) != 0) {
        audio::play_effect({EffectShape::Sine, 988.0F, 988.0F, 0.06F, 0.2F, 0.0F});
        audio::play_effect({EffectShape::Sine, 988.0F, 988.0F, 0.06F, 0.2F, 0.12F});
    }
    if ((events & NewWind) != 0) {
        audio::play_effect({EffectShape::Noise, 600.0F, 1600.0F, 0.8F, 0.25F, 0.0F});
    }
}

/* --------------------------------- Drawing -------------------------------- */

void MailGame::drawIsland(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Sea);
    constexpr int X = static_cast<int>(IslandX);
    constexpr int Y = static_cast<int>(IslandY);
    constexpr int R = static_cast<int>(IslandRadius);
    // Bays and points around a circle.
    const auto land = [&canvas](int more, std::uint32_t color) {
        gfx::fillSmoothCircle(canvas, X, Y, R - 6 + more, color);
        for (int part = 0; part < 8; ++part) {
            const auto place = motion_game::around(static_cast<float>(part) * 45.0F + 12.0F, R - 26.0F, X, Y);
            gfx::fillSmoothCircle(canvas, place.x, place.y, 22 + (part * 5) % 9 + more, color);
        }
    };
    land(9, Shallow);
    land(3, Sand);
    land(-3, Grass);

    const auto& houses = _rules.houses();
    for (std::size_t index = 1; index < houses.size(); ++index) {
        gfx::drawWideLine(canvas, rounded(houses[0].place.x), rounded(houses[0].place.y),
                          rounded(houses[index].place.x), rounded(houses[index].place.y), 2.5F, Path);
    }
    for (int tree = 0; tree < 46; ++tree) {
        const auto seed  = static_cast<std::uint32_t>(tree + 3) * 2654435761U;
        const auto place = motion_game::around(static_cast<float>(seed >> 20U) * 0.0879F,
                                               20.0F + static_cast<float>(seed >> 12U & 63U), X, Y);
        const bool free  = std::all_of(houses.begin(), houses.end(), [&place](const House& house) {
            return std::hypot(house.place.x - static_cast<float>(place.x),
                               house.place.y - static_cast<float>(place.y)) > GardenRadius + 5.0F;
        });
        if (free) {
            gfx::fillSmoothCircle(canvas, place.x + 1, place.y + 2, 6, Shadow);
            gfx::fillSmoothCircle(canvas, place.x, place.y, 6, Leaves);
        }
    }
    for (const auto& house : houses) {
        const int x = rounded(house.place.x);
        const int y = rounded(house.place.y);
        gfx::fillSmoothCircle(canvas, x, y, static_cast<int>(GardenRadius) - 4, Garden);
        drawHouse(canvas, x, y, Roofs[house.look % Roofs.size()]);
    }
}

void MailGame::drawOrders(lgfx::LGFX_Sprite& canvas) const
{
    for (const auto& house : _rules.houses()) {
        if (house.waiting <= 0.0F) {
            continue;
        }
        const int x      = rounded(house.place.x);
        const int y      = rounded(house.place.y);
        const float part = house.waiting / house.patience;
        const bool late  = part < 0.3F;
        const auto color = late ? Danger : White;
        constexpr int R  = static_cast<int>(GardenRadius);
        // The ring closes while the time goes.
        gfx::fillArc(canvas, x, y, R, R - 4, -90.0F, -90.0F + 360.0F * std::max(0.02F, part), color);
        // A letter above the roof.
        const int up = y - 21 - rounded(std::abs(std::sin(_time * (late ? 9.0F : 4.0F))) * 4.0F);
        gfx::fillSmoothRoundRect(canvas, x - 12, up - 9, 24, 18, 5, Dark);
        gfx::fillSmoothRoundRect(canvas, x - 10, up - 7, 20, 14, 3, White);
        gfx::drawWideLine(canvas, x - 8, up - 5, x, up + 1, 1.0F, Dark);
        gfx::drawWideLine(canvas, x + 8, up - 5, x, up + 1, 1.0F, Dark);
    }
}

void MailGame::drawParcels(lgfx::LGFX_Sprite& canvas) const
{
    for (const auto& parcel : _rules.parcels()) {
        if (parcel.left <= 0.0F) {
            continue;
        }
        // Smaller and smaller down there.
        const float high = parcel.left / FallSeconds;
        const int x      = rounded(parcel.place.x);
        const int y      = rounded(parcel.place.y);
        const int chute  = rounded(6.0F + 6.0F * high);
        gfx::fillSmoothCircle(canvas, x, y, chute + 2, Dark);
        gfx::fillSmoothCircle(canvas, x, y, chute, Chute);
        gfx::fillSmoothCircle(canvas, x, y, std::max(2, chute / 2), White);
        drawParcel(canvas, x, y + chute / 2, rounded(2.0F + 2.0F * high));
    }
}

void MailGame::drawWind(lgfx::LGFX_Sprite& canvas) const
{
    // The sock on its pole, longer when the wind is stronger.
    constexpr int X      = 28;
    constexpr int Y      = 208;
    const Vector& wind   = _rules.wind();
    const float strength = std::hypot(wind.x, wind.y);
    gfx::fillSmoothCircle(canvas, X, Y, 26, Theme.surface);
    if (strength < 2.0F) {
        gfx::fillSmoothCircle(canvas, X, Y, 4, Dark);
        return;
    }
    const float way     = std::atan2(wind.x, -wind.y) / Radians + 4.0F * std::sin(_time * 5.0F);
    const float length  = 16.0F + std::min(20.0F, strength * 0.9F);
    constexpr int Parts = 4;
    const auto pole     = motion_game::around(way, -length / 2.0F, X, Y);
    for (int part = 0; part < Parts; ++part) {
        const auto from = motion_game::around(way, length * static_cast<float>(part) / Parts, pole.x, pole.y);
        const auto to   = motion_game::around(way, length * static_cast<float>(part + 1) / Parts, pole.x, pole.y);
        // Wide at the pole and narrow at the end.
        const float radius = 7.0F - 1.4F * static_cast<float>(part);
        gfx::drawWedgeLine(canvas, from.x, from.y, to.x, to.y, radius, radius - 1.4F, part % 2 == 0 ? SockLine : Sand);
    }
    gfx::fillSmoothCircle(canvas, pole.x, pole.y, 4, Dark);
}

void MailGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (_island != nullptr) {
        _island->pushSprite(&canvas, 0, 0);
    } else {
        drawIsland(canvas);
    }
    drawOrders(canvas);
    for (const auto& item : _puffs.items()) {
        if (item.alive()) {
            gfx::fillSmoothCircle(canvas, rounded(item.x), rounded(item.y), std::max(1, rounded(item.currentRadius())),
                                  item.color);
        }
    }
    if (_rules.helped()) {
        const auto place = _rules.landing();
        const int x      = rounded(place.x);
        const int y      = rounded(place.y);
        // M5GFX cannot draw an arc that is wholly above or below the screen.
        if (y > -8 && y < ScreenSize + 8) {
            gfx::fillArc(canvas, x, y, 8, 6, 0.0F, 360.0F, Danger);
        }
        gfx::fillSmoothCircle(canvas, x, y, 2, Danger);
    }
    drawParcels(canvas);
    if (const auto then = ghost()) {
        drawPlane(canvas, then->x, then->y, then->angle, 0.0F, 0.9F, _time * 37.0F, GhostWings, GhostBody, GhostEdge);
    }
    const auto& plane = _rules.plane();
    drawPlane(canvas, plane.x, plane.y, _rules.heading(), _rules.bank(), 1.0F, _time * 37.0F);
    drawWind(canvas);
    drawGap(canvas, ScreenSize / 2, 19);

    gfx::fillSmoothRoundRect(canvas, 6, 6, 58, 26, 13, Theme.surface);
    write(canvas, std::to_string(_rules.score()).c_str(), 35, 19, SmallFont, Theme.text, Theme.surface);
    const float left  = _rules.secondsLeft();
    const bool ending = left <= LastSeconds;
    gfx::fillSmoothRoundRect(canvas, 188, 6, 46, 26, 13, ending ? Danger : Theme.surface);
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), 211, 19, SmallFont,
          ending ? White : Theme.text, ending ? Danger : Theme.surface);
    if (_show_points > 0.0F) {
        const Vector& last     = _rules.lastPlace();
        const int x            = std::clamp(rounded(last.x), 34, ScreenSize - 34);
        const int y            = std::clamp(rounded(last.y) - 30 - rounded((1.1F - _show_points) * 14.0F), 48, 220);
        const std::string text = _wasted ? "Missed" : "+" + std::to_string(_rules.lastPoints());
        const int width        = _wasted ? 68 : 48;
        gfx::fillSmoothRoundRect(canvas, x - width / 2, y - 13, width, 26, 13, Theme.surface);
        write(canvas, text.c_str(), x, y, SmallFont, _wasted ? Danger : Theme.text, Theme.surface);
    }
}

void MailGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    gfx::fillSmoothRoundRect(canvas, 24, 22, 192, 144, 26, Grass);
    constexpr int HouseX = 156;
    constexpr int Y      = 100;
    gfx::fillSmoothCircle(canvas, HouseX, Y, 26, Garden);
    drawHouse(canvas, HouseX, Y, Roofs[0]);
    // It drops before the house: the parcel goes on.
    const float part = std::fmod(seconds / 2.8F, 1.0F);
    const float x    = 44.0F + 152.0F * part;
    if (part > 0.3F && part < 0.72F) {
        const float fall = (part - 0.3F) / 0.42F;
        const int chute  = rounded(12.0F - 5.0F * fall);
        const int box_x  = 90 + rounded(static_cast<float>(HouseX - 90) * fall);
        gfx::fillSmoothCircle(canvas, box_x, Y, chute + 2, Dark);
        gfx::fillSmoothCircle(canvas, box_x, Y, chute, Chute);
        gfx::fillSmoothCircle(canvas, box_x, Y, chute / 2, White);
        drawParcel(canvas, box_x, Y + chute / 2, 3);
    }
    drawPlane(canvas, x, 100.0F - 34.0F * std::sin(part * 3.14F) * (part > 0.3F ? 1.0F : part / 0.3F), 90.0F, 0.0F,
              1.2F, seconds * 37.0F);
}

}  // namespace mail_plane
