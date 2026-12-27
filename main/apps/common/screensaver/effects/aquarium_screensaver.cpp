/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "aquarium_screensaver.h"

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

constexpr std::uint32_t Air       = 0xF1F7FA;
constexpr std::uint32_t Water     = 0xA9DCEB;
constexpr std::uint32_t DeepWater = 0x93CEE3;
constexpr std::uint32_t Sand      = 0xF6E3B4;
constexpr std::uint32_t Pebble    = 0xE7CC93;
constexpr std::uint32_t Ink       = 0x2E5B73;
constexpr std::uint32_t White     = 0xFFFFFF;
constexpr std::uint32_t Cheek     = 0xF7A9A0;
constexpr std::uint32_t CrabColor = 0xF2836F;
constexpr std::uint32_t StarColor = 0xF9B66B;

enum class Extra : std::uint8_t {
    None,
    Whiskers,
    Moon,
    Crown,
};

struct Dress {
    std::uint32_t body;
    std::uint32_t fins;
    std::uint32_t stripes;
    Extra extra = Extra::None;
};

constexpr int OwnFish = 5;

// The fish that are always there, then those of Gone Fishing in their order.
constexpr std::array<Dress, OwnFish + gone_fishing::AllFish.size()> Dresses = {{
    {0xFFB56B, 0xF7935A, 0xFFF6E6},
    {0xF7B7CB, 0xEE93B0, 0xF7B7CB},
    {0xFFE08A, 0xF6C453, 0x8FB4E0},
    {0xC3B1F0, 0xA48FE0, 0xC3B1F0},
    {0x9FE0C4, 0x6FC9A6, 0x9FE0C4},
    {0xC6D3D7, 0xA9B8BE, 0xA9B8BE},
    {0xF6D06B, 0xF2B56B, 0xFBE7A8},
    {0xA8E0CF, 0x7CC7B4, 0xE3F7EF},
    {0xA9C8EE, 0x7FA9DC, 0x5F86C4},
    {0xF9D3DB, 0xF7B9C6, 0xEE8FA3},
    {0xD8B898, 0xB59272, 0xD8B898, Extra::Whiskers},
    {0xC9BAF0, 0xA58FDC, 0xC9BAF0, Extra::Moon},
    {0xF6C453, 0xE0A83E, 0xE0A83E, Extra::Crown},
}};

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
            // From 8 to 14 pixels between the smallest fish and the largest one.
            const float length = std::sqrt(static_cast<float>(size) / static_cast<float>(AllFish.back().largest));
            guests.push_back({OwnFish + static_cast<int>(index), 6.0F + 8.0F * length});
        }
    }
    return guests;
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
}

bool AquariumScreensaver::update(std::uint32_t now)
{
    const auto elapsed = now - _last_frame;
    if (elapsed < FrameInterval) {
        return false;
    }
    _last_frame = now;

    aquarium::Motion motion;
    // Without the sensor it is an aquarium that does not move.
    if (_sensor.update()) {
        const auto& up    = _sensor.input().up();
        const auto& force = _sensor.sample().acceleration;
        motion.up         = {up.x, up.y};
        motion.turn       = _sensor.input().turnRate();
        if (force.x != 0.0F || force.y != 0.0F || force.z != 0.0F) {
            motion.force = std::sqrt(force.x * force.x + force.y * force.y + force.z * force.z);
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

float AquariumScreensaver::water(float x) const
{
    return _aquarium.surface(x);
}

float AquariumScreensaver::deep(float x) const
{
    return -14.0F + 7.0F * std::sin(x * 0.03F + _aquarium.time() * 0.5F);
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
        const float sway = up * (5.0F * std::sin(_aquarium.time() * 1.3F + x * 0.1F + up * 2.5F) +
                                 std::clamp(_aquarium.flow() * 9.0F, -22.0F, 22.0F));
        const Pixel to   = at(x + sway, sand(x) + height * up);
        const float wide = 5.0F - 3.0F * up;
        canvas.drawWedgeLine(from.x, from.y, to.x, to.y, wide + 0.6F, wide, color);
        from = to;
    }
}

void AquariumScreensaver::drawFish(lgfx::LGFX_Sprite& canvas, const aquarium::Fish& fish) const
{
    const auto& dress = Dresses[static_cast<std::size_t>(fish.kind) % Dresses.size()];
    const float size  = fish.size;
    // It turns by getting shorter, never thinner than its face.
    const float side = fish.facing >= 0.0F ? std::max(fish.facing, 0.25F) : std::min(fish.facing, -0.25F);
    const float nose = std::clamp(fish.speed.y * 0.012F, -0.5F, 0.5F);
    const auto spot  = [&](float along, float up) {
        const float x = along * size;
        const float y = up * size + x * nose;
        return at(fish.place.x + x * side, fish.place.y + y);
    };
    const auto body = [&](float border, std::uint32_t color) {
        const Pixel head = spot(0.30F, 0.0F);
        const Pixel back = spot(-0.55F, 0.0F);
        canvas.drawWedgeLine(head.x, head.y, back.x, back.y, size * 0.72F + border, size * 0.34F + border, color);
    };
    const auto tail = [&](float border, std::uint32_t color) {
        const float swing = 0.25F * std::sin(fish.swing);
        const Pixel root  = spot(-0.75F, 0.0F);
        for (const float up : {0.55F, -0.55F}) {
            const Pixel tip = spot(-1.35F - (up > 0.0F ? swing : -swing), up);
            canvas.drawWedgeLine(root.x, root.y, tip.x, tip.y, size * 0.12F + border, size * 0.26F + border, color);
        }
    };
    const auto fin = [&](float border, std::uint32_t color) {
        const Pixel from = spot(0.15F, 0.55F);
        const Pixel to   = spot(-0.30F, 0.88F);
        canvas.drawWedgeLine(from.x, from.y, to.x, to.y, size * 0.26F + border, size * 0.12F + border, color);
    };
    constexpr float Line = 2.4F;
    tail(Line, Ink);
    fin(Line, Ink);
    body(Line, Ink);
    tail(0.0F, dress.fins);
    fin(0.0F, dress.fins);
    body(0.0F, dress.body);
    if (dress.stripes != dress.body) {
        for (const float along : {-0.12F, -0.52F}) {
            const float tall = along > -0.3F ? 0.42F : 0.24F;
            const Pixel up   = spot(along, tall);
            const Pixel down = spot(along, -tall);
            canvas.drawWedgeLine(up.x, up.y, down.x, down.y, size * 0.09F, size * 0.09F, dress.stripes);
        }
    }
    if (dress.extra == Extra::Moon) {
        const Pixel moon   = spot(-0.22F, 0.05F);
        const Pixel shadow = spot(-0.08F, 0.10F);
        canvas.fillSmoothCircle(moon.x, moon.y, std::max(2, rounded(size * 0.30F)), 0xFBE7A8U);
        canvas.fillSmoothCircle(shadow.x, shadow.y, std::max(2, rounded(size * 0.25F)), dress.body);
    } else if (dress.extra == Extra::Crown) {
        const Pixel base = spot(0.32F, 0.80F);
        for (const float along : {0.08F, 0.34F, 0.60F}) {
            const Pixel point = spot(along, 1.22F);
            canvas.drawWedgeLine(base.x, base.y, point.x, point.y, size * 0.16F + 1.6F, size * 0.05F + 1.6F, Ink);
        }
        for (const float along : {0.08F, 0.34F, 0.60F}) {
            const Pixel point = spot(along, 1.22F);
            canvas.drawWedgeLine(base.x, base.y, point.x, point.y, size * 0.16F, size * 0.05F, 0xFBE7A8U);
        }
    } else if (dress.extra == Extra::Whiskers) {
        for (const float along : {0.72F, 0.98F}) {
            const Pixel lip = spot(0.80F, -0.30F);
            const Pixel end = spot(along, -0.78F + 0.06F * std::sin(fish.swing));
            canvas.drawWedgeLine(lip.x, lip.y, end.x, end.y, 1.0F, 0.7F, Ink);
        }
    }
    // A small fin that beats.
    const Pixel root = spot(0.0F, -0.16F);
    const Pixel tip  = spot(-0.28F, -0.34F + 0.12F * std::sin(fish.swing * 2.0F));
    canvas.drawWedgeLine(root.x, root.y, tip.x, tip.y, size * 0.10F, size * 0.14F, dress.fins);

    const Pixel eye   = spot(0.48F, 0.14F);
    const Pixel cheek = spot(0.34F, -0.22F);
    canvas.fillSmoothCircle(cheek.x, cheek.y, std::max(1, rounded(size * 0.10F)), Cheek);
    // Wide eyes after a fright.
    const float wide = 0.13F + 0.06F * fish.fear;
    canvas.fillSmoothCircle(eye.x, eye.y, std::max(2, rounded(size * wide)), Ink);
    const Pixel mouth = spot(0.74F, -0.20F);
    const Pixel smile = spot(0.90F, -0.10F);
    canvas.drawWedgeLine(mouth.x, mouth.y, smile.x, smile.y, 0.8F, 0.8F, Ink);
}

void AquariumScreensaver::drawCrab(lgfx::LGFX_Sprite& canvas) const
{
    const auto& crab = _aquarium.crab();
    const float base = sand(crab.x) + 6.0F;
    const float hop  = crab.moving ? 1.2F * std::abs(std::sin(crab.steps)) : 0.0F;
    const auto spot  = [&](float x, float y) { return at(crab.x + x, base + hop + y); };
    const auto line  = [&](Pixel from, Pixel to, float radius, std::uint32_t color) {
        canvas.drawWedgeLine(from.x, from.y, to.x, to.y, radius, radius, color);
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
        canvas.fillSmoothCircle(claw.x, claw.y, 5, Ink);
        canvas.fillSmoothCircle(claw.x, claw.y, 3, CrabColor);
        const Pixel eye = spot(side * 4.0F, 11.0F);
        line(spot(side * 4.0F, 4.0F), eye, 1.2F, Ink);
        canvas.fillSmoothCircle(eye.x, eye.y, 2, Ink);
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
            canvas.drawWedgeLine(center.x, center.y, tip.x, tip.y, 3.4F + border, 1.4F + border, color);
        }
    }
}

void AquariumScreensaver::draw(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Water);
    drawBand(canvas, &AquariumScreensaver::deep, -Far, DeepWater);
    for (const auto& weed : Weeds) {
        drawWeed(canvas, weed.x, weed.height, weed.color);
    }
    for (const auto& bubble : _aquarium.bubbles()) {
        const Pixel place = at(bubble.place.x, bubble.place.y);
        const int radius  = rounded(bubble.radius);
        canvas.fillSmoothCircle(place.x, place.y, radius, White);
        if (radius > 2) {
            canvas.fillSmoothCircle(place.x, place.y, radius - 2, Water);
        }
    }
    for (const auto& fish : _aquarium.fish()) {
        drawFish(canvas, fish);
    }
    drawBand(canvas, &AquariumScreensaver::water, Far, Air);
    // The edge of the water.
    Pixel from = at(-Far, water(-Far));
    for (int piece = 1; piece <= Pieces; ++piece) {
        const float x  = -Far + 2.0F * Far * static_cast<float>(piece) / Pieces;
        const Pixel to = at(x, water(x));
        canvas.drawWedgeLine(from.x, from.y, to.x, to.y, 2.0F, 2.0F, White);
        from = to;
    }
    drawBand(canvas, &AquariumScreensaver::sand, -Far, Sand);
    for (int index = 0; index < 9; ++index) {
        const float x     = -100.0F + 25.0F * static_cast<float>(index) + 6.0F * static_cast<float>(index % 3);
        const Pixel place = at(x, sand(x) - 9.0F - 7.0F * static_cast<float>(index * 5 % 4));
        canvas.fillSmoothCircle(place.x, place.y, 1 + index % 2, Pebble);
    }
    drawStar(canvas, -34.0F);
    drawCrab(canvas);
}

}  // namespace screensaver
