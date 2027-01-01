/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "aquarium_screensaver.h"

#include "fish_picture.h"
#include "water_picture.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_gone_fishing/fish.h>
#include <array>
#include <cmath>
#include <hal/hal.h>
#include <utility>
#include <vector>

namespace {

constexpr std::uint32_t FrameInterval = 33;

// From the center to a corner, and a little more.
constexpr float Far  = 176.0F;
constexpr int Pieces = 16;

constexpr std::uint32_t SkyInterval = 20 * 1000;

constexpr std::uint32_t Sand      = 0xF6E3B4;
constexpr std::uint32_t Pebble    = 0xE7CC93;
constexpr std::uint32_t Ink       = 0x2E5B73;
constexpr std::uint32_t White     = 0xFFFFFF;
constexpr std::uint32_t CrabColor = 0xF2836F;
constexpr std::uint32_t StarColor = 0xF9B66B;
constexpr std::uint32_t SunColor  = 0xFFD66E;
constexpr std::uint32_t MoonColor = 0xFFF1C9;

struct Weed {
    float x;
    float height;
    std::uint32_t color;
};

constexpr std::array<Weed, 7> Weeds = {{
    {-84.0F, 44.0F, 0x7CC49A},
    {-72.0F, 66.0F, 0x5FB187},
    {-60.0F, 36.0F, 0x7CC49A},
    {34.0F, 30.0F, 0xF0A3B5},
    {58.0F, 54.0F, 0x5FB187},
    {72.0F, 74.0F, 0x7CC49A},
    {86.0F, 40.0F, 0x5FB187},
}};

// Those that were caught in Gone Fishing live here, from the rarest one.
std::vector<aquarium::Guest> caughtFish()
{
    using gone_fishing::AllFish;
    const auto album = gone_fishing::Album::parse(GetHAL().loadAppText(gone_fishing::AlbumKey));
    std::vector<aquarium::Guest> guests;
    for (std::size_t index = AllFish.size(); index-- > 0;) {
        const int size = album.size(index);
        if (size > 0) {
            // From 9 to 15 pixels between the smallest fish and the largest one.
            const float length = std::sqrt(static_cast<float>(size) / static_cast<float>(AllFish.back().largest));
            guests.push_back({aquarium::OwnFish + static_cast<int>(index), 7.0F + 8.0F * length});
        }
    }
    return guests;
}

int minuteNow()
{
    DateTime time;
    return GetHAL().getDateTime(time) ? time.hour * 60 + time.minute : -1;
}

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

}  // namespace

namespace screensaver {

void AquariumScreensaver::init(int width, int height, std::uint32_t now)
{
    _center_x   = static_cast<float>(width) / 2.0F;
    _center_y   = static_cast<float>(height) / 2.0F;
    _last_frame = now;
    _aquarium   = aquarium::Aquarium(GetHAL().randomU32(), caughtFish());
    _sensor.start();
    _sky    = aquarium::skyAt(minuteNow());
    _sky_at = now;
}

bool AquariumScreensaver::update(std::uint32_t now)
{
    const auto elapsed = now - _last_frame;
    if (elapsed < FrameInterval) {
        return false;
    }
    _last_frame = now;
    if (now - _sky_at >= SkyInterval) {
        _sky    = aquarium::skyAt(minuteNow());
        _sky_at = now;
    }

    aquarium::Motion motion;
    // Without the sensor it is an aquarium that does not move.
    if (_sensor.update()) {
        const auto& up    = _sensor.input().up();
        const auto& force = _sensor.sample().acceleration;
        motion.up         = {up.x, up.y};
        motion.turn       = _sensor.input().turnRate();
        if (force.x != 0.0F || force.y != 0.0F || force.z != 0.0F) {
            motion.force = std::sqrt(force.x * force.x + force.y * force.y + force.z * force.z);
            motion.push  = {force.x - up.x, force.y - up.y};
        }
    }
    _aquarium.step(static_cast<float>(std::min(elapsed, std::uint32_t{100})) / 1000.0F, motion);

    const float radians = _aquarium.angle() * 0.01745329F;
    _sin                = std::sin(radians);
    _cos                = std::cos(radians);
    return true;
}

AquariumScreensaver::Pixel AquariumScreensaver::at(float x, float y) const
{
    return {rounded(_center_x + x * _cos + y * _sin), rounded(_center_y + x * _sin - y * _cos)};
}

float AquariumScreensaver::deep(float x) const
{
    // The waves are smaller below.
    return -14.0F + 7.0F * std::sin(x * 0.03F + _aquarium.time() * 0.5F) +
           0.4F * (_aquarium.surface(x) - _aquarium.surface(0.0F));
}

float AquariumScreensaver::sand(float x) const
{
    return _aquarium.floor(x);
}

// Everything between an edge and a height out of the screen.
void AquariumScreensaver::drawBand(lgfx::LGFX_Sprite& canvas, float (AquariumScreensaver::*edge)(float x) const,
                                   float away, std::uint32_t color) const
{
    Pixel near = at(-Far, (this->*edge)(-Far));
    Pixel far  = at(-Far, away);
    for (int piece = 1; piece <= Pieces; ++piece) {
        const float x         = -Far + 2.0F * Far * static_cast<float>(piece) / Pieces;
        const Pixel next_near = at(x, (this->*edge)(x));
        const Pixel next_far  = at(x, away);
        canvas.fillTriangle(near.x, near.y, far.x, far.y, next_near.x, next_near.y, color);
        canvas.fillTriangle(far.x, far.y, next_near.x, next_near.y, next_far.x, next_far.y, color);
        near = next_near;
        far  = next_far;
    }
}

void AquariumScreensaver::drawWeed(lgfx::LGFX_Sprite& canvas, float x, float height, std::uint32_t color) const
{
    constexpr int Parts = 5;
    Pixel from          = at(x, sand(x) - 4.0F);
    for (int part = 1; part <= Parts; ++part) {
        const float up   = static_cast<float>(part) / Parts;
        const float flow = _aquarium.current(x, sand(x) + height * up).x;
        const float sway = up * (5.0F * std::sin(_aquarium.time() * 1.3F + x * 0.1F + up * 2.5F) +
                                 std::clamp(flow * 0.35F, -26.0F, 26.0F));
        // Bent ones are not longer.
        const Pixel to   = at(x + sway, sand(x) + height * up - 0.4F * std::abs(sway) * up);
        const float wide = 5.0F - 3.0F * up;
        gfx::drawWedgeLine(canvas, from.x, from.y, to.x, to.y, wide + 0.6F, wide, lit(color));
        from = to;
    }
}

void AquariumScreensaver::drawFish(lgfx::LGFX_Sprite& canvas, const aquarium::Fish& fish) const
{
    // It turns by getting shorter, never thinner than its face.
    const float side  = fish.facing >= 0.0F ? std::max(fish.facing, 0.42F) : std::min(fish.facing, -0.42F);
    const float nose  = std::clamp(fish.speed.y * 0.012F, -0.5F, 0.5F);
    const float x     = fish.place.x;
    const float y     = fish.place.y;
    const float ahead = fish.size * side;
    const float rise  = fish.size * nose * std::abs(side);

    aquarium::FishPose pose;
    pose.center = {_center_x + x * _cos + y * _sin, _center_y + x * _sin - y * _cos};
    // Turned by the water, counterclockwise.
    const float roll_sin = std::sin(fish.roll);
    const float roll_cos = std::cos(fish.roll);
    const auto turned    = [&](float right, float above) -> gfx::Point {
        const float to_right = right * roll_cos - above * roll_sin;
        const float to_top   = right * roll_sin + above * roll_cos;
        return {to_right * _cos + to_top * _sin, to_right * _sin - to_top * _cos};
    };
    pose.along = turned(ahead, rise);
    pose.up    = turned(0.0F, fish.size);
    pose.size  = fish.size;
    pose.swing = fish.swing;
    pose.fear  = fish.fear;
    // They stay easier to see than the rest.
    pose.shade = _sky.shade * 0.6F;
    aquarium::drawFish(canvas, fish.kind, pose);
}

void AquariumScreensaver::drawCrab(lgfx::LGFX_Sprite& canvas) const
{
    const auto& crab = _aquarium.crab();
    const float base = sand(crab.x) + 6.0F;
    const float hop  = crab.moving ? 1.2F * std::abs(std::sin(crab.steps)) : 0.0F;
    const auto spot  = [&](float x, float y) { return at(crab.x + x, base + hop + y); };
    const auto line  = [&](Pixel from, Pixel to, float radius, std::uint32_t color) {
        gfx::drawWedgeLine(canvas, from.x, from.y, to.x, to.y, radius, radius, lit(color));
    };
    for (const float side : {-1.0F, 1.0F}) {
        for (int leg = 0; leg < 2; ++leg) {
            const float reach = 12.0F + 3.0F * static_cast<float>(leg);
            const float step = crab.moving ? 2.0F * std::sin(crab.steps + 2.0F * static_cast<float>(leg) + side) : 0.0F;
            line(spot(side * 7.0F, 0.0F), spot(side * (reach + step), -6.0F - hop), 1.3F, Ink);
        }
        // The claws greet when it stands still.
        const float wave = crab.moving ? 0.0F : 2.5F * std::sin(_aquarium.time() * 5.0F) * (side > 0.0F ? 1.0F : 0.0F);
        line(spot(side * 9.0F, 2.0F), spot(side * 15.0F, 9.0F + wave), 1.6F, Ink);
        const Pixel claw = spot(side * 15.5F, 11.0F + wave);
        gfx::fillSmoothCircle(canvas, claw.x, claw.y, 5, lit(Ink));
        gfx::fillSmoothCircle(canvas, claw.x, claw.y, 3, lit(CrabColor));
        const Pixel eye = spot(side * 4.0F, 11.0F);
        line(spot(side * 4.0F, 4.0F), eye, 1.2F, Ink);
        gfx::fillSmoothCircle(canvas, eye.x, eye.y, 2, lit(Ink));
    }
    const Pixel left  = spot(-4.0F, 0.0F);
    const Pixel right = spot(4.0F, 0.0F);
    line(left, right, 8.4F, Ink);
    line(left, right, 6.2F, CrabColor);
    line(spot(-2.0F, -1.5F), spot(0.0F, -2.5F), 0.8F, Ink);
    line(spot(0.0F, -2.5F), spot(2.0F, -1.5F), 0.8F, Ink);
}

void AquariumScreensaver::drawStar(lgfx::LGFX_Sprite& canvas, float x) const
{
    const float y      = sand(x) - 19.0F;
    const Pixel center = at(x, y);
    for (const auto& [border, color] : {std::pair<float, std::uint32_t>{2.0F, Ink}, {0.0F, StarColor}}) {
        for (int arm = 0; arm < 5; ++arm) {
            const float angle = 0.3F + 1.2566F * static_cast<float>(arm);
            const Pixel tip   = at(x + 8.0F * std::sin(angle), y + 8.0F * std::cos(angle));
            gfx::drawWedgeLine(canvas, center.x, center.y, tip.x, tip.y, 3.4F + border, 1.4F + border, lit(color));
        }
    }
}

std::uint32_t AquariumScreensaver::lit(std::uint32_t color) const
{
    return aquarium::mix(color, aquarium::NightTint, _sky.shade);
}

void AquariumScreensaver::drawSky(lgfx::LGFX_Sprite& canvas) const
{
    // Across the sky, higher in the middle.
    const auto place = [this](float way) {
        return at(-88.0F + 176.0F * way, 82.0F + 18.0F * std::sin(way * 3.1415927F));
    };
    if (_sky.stars > 0.0F) {
        for (int index = 0; index < 9; ++index) {
            const float x     = -96.0F + 24.0F * static_cast<float>(index);
            const Pixel spot  = at(x, 80.0F + 7.0F * static_cast<float>(index * 5 % 6));
            const float blink = 0.65F + 0.35F * std::sin(_aquarium.time() * 1.1F + static_cast<float>(index * 2));
            gfx::fillSmoothCircle(canvas, spot.x, spot.y, 1, aquarium::mix(_sky.air, White, _sky.stars * blink));
        }
    }
    if (_sky.sun >= 0.0F) {
        const Pixel sun = place(_sky.sun);
        gfx::fillSmoothCircle(canvas, sun.x, sun.y, 16, aquarium::mix(_sky.air, SunColor, 0.35F));
        gfx::fillSmoothCircle(canvas, sun.x, sun.y, 11, SunColor);
    }
    if (_sky.moon >= 0.0F) {
        const Pixel moon = place(_sky.moon);
        const Pixel dark = place(_sky.moon + 0.035F);
        gfx::fillSmoothCircle(canvas, moon.x, moon.y, 11,
                              aquarium::mix(_sky.air, MoonColor, std::max(0.3F, _sky.stars)));
        gfx::fillSmoothCircle(canvas, dark.x, dark.y - 2, 9, _sky.air);
    }
}

void AquariumScreensaver::drawWaterBody(lgfx::LGFX_Sprite& canvas) const
{
    aquarium::WaterLine line;
    line.sine   = _sin;
    line.cosine = _cos;
    for (std::size_t index = 0; index < line.heights.size(); ++index) {
        line.heights[index] = _aquarium.surface(static_cast<float>(2 * static_cast<int>(index) - line.Reach));
    }
    const auto [lowest, highest] = std::minmax_element(line.heights.begin(), line.heights.end());
    line.lowest                  = *lowest;
    line.highest                 = *highest;
    aquarium::drawWater(canvas, line, _sky.water, lit(White));
    for (const auto& drop : _aquarium.drops()) {
        if (drop.radius > 0.0F) {
            const Pixel place = at(drop.place.x, drop.place.y);
            const int radius  = std::max(1, rounded(drop.radius));
            gfx::fillSmoothCircle(canvas, place.x, place.y, radius + 1, lit(White));
            gfx::fillSmoothCircle(canvas, place.x, place.y, radius - 1, _sky.water);
        }
    }
}

void AquariumScreensaver::drawRays(lgfx::LGFX_Sprite& canvas) const
{
    if (_sky.sun < 0.0F) {
        return;
    }
    // They come from where the sun is.
    const float lean          = 34.0F * (0.5F - _sky.sun);
    const std::uint32_t color = aquarium::mix(_sky.water, White, 0.20F * (1.0F - _sky.shade));
    for (int index = 0; index < 3; ++index) {
        const float order = static_cast<float>(index);
        const float x     = -62.0F + 58.0F * order + 9.0F * std::sin(_aquarium.time() * 0.31F + order * 2.1F);
        const float wide  = 9.0F + 4.0F * std::sin(_aquarium.time() * 0.47F + order * 1.7F);
        const Pixel left  = at(x - wide, _aquarium.surface(x - wide) - 2.0F);
        const Pixel right = at(x + wide, _aquarium.surface(x + wide) - 2.0F);
        const Pixel down  = at(x - lean - 1.7F * wide, -24.0F);
        const Pixel end   = at(x - lean + 1.7F * wide, -24.0F);
        canvas.fillTriangle(left.x, left.y, right.x, right.y, down.x, down.y, color);
        canvas.fillTriangle(right.x, right.y, down.x, down.y, end.x, end.y, color);
    }
}

void AquariumScreensaver::draw(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(_sky.air);
    drawSky(canvas);
    drawWaterBody(canvas);
    drawRays(canvas);
    drawBand(canvas, &AquariumScreensaver::deep, -Far, _sky.deep);
    for (const auto& weed : Weeds) {
        drawWeed(canvas, weed.x, weed.height, weed.color);
    }
    for (const auto& bubble : _aquarium.bubbles()) {
        const Pixel place = at(bubble.place.x, bubble.place.y);
        const int radius  = rounded(bubble.radius);
        gfx::fillSmoothCircle(canvas, place.x, place.y, radius, lit(White));
        if (radius > 2) {
            gfx::fillSmoothCircle(canvas, place.x, place.y, radius - 2, _sky.water);
        }
    }
    for (const auto& fizz : _aquarium.fizz()) {
        if (fizz.radius > 0.0F) {
            const Pixel place = at(fizz.place.x, fizz.place.y);
            gfx::fillSmoothCircle(canvas, place.x, place.y, rounded(fizz.radius), lit(White));
        }
    }
    for (const auto& fish : _aquarium.fish()) {
        drawFish(canvas, fish);
    }
    for (std::size_t index = 0; index < _aquarium.grains().size(); ++index) {
        const auto& grain = _aquarium.grains()[index];
        if (grain.afloat) {
            const Pixel place = at(grain.place.x, grain.place.y);
            gfx::fillSmoothCircle(canvas, place.x, place.y, index % 3 == 0 ? 2 : 1,
                                  lit(index % 2 == 0 ? Sand : Pebble));
        }
    }
    drawBand(canvas, &AquariumScreensaver::sand, -Far, lit(Sand));
    for (int index = 0; index < 9; ++index) {
        const float x     = -100.0F + 25.0F * static_cast<float>(index) + 6.0F * static_cast<float>(index % 3);
        const Pixel place = at(x, sand(x) - 9.0F - 7.0F * static_cast<float>(index * 5 % 4));
        gfx::fillSmoothCircle(canvas, place.x, place.y, 1 + index % 2, lit(Pebble));
    }
    drawStar(canvas, -34.0F);
    drawCrab(canvas);
}

}  // namespace screensaver
