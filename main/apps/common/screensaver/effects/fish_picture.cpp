/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "fish_picture.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/app_gone_fishing/fish.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace aquarium {

namespace {

using gfx::Point;
using gfx::Polygon;

constexpr std::uint32_t Ink   = 0x2E5B73;
constexpr std::uint32_t White = 0xFFFFFF;
constexpr std::uint32_t Cheek = 0xF58F8F;
constexpr std::uint32_t Gold  = 0xFFE08A;
constexpr float Border        = 1.7F;

enum class Pattern : std::uint8_t {
    None,
    Bands,
    Line,
    Spots,
    Moon,
    Scales,
};

enum class Extra : std::uint8_t {
    None,
    Whiskers,
    Crown,
};

// Heights of the back and of the belly, from the nose to the root of the tail.
constexpr std::array<float, 7> Stations = {1.0F, 0.80F, 0.50F, 0.15F, -0.20F, -0.52F, -0.80F};

struct Shape {
    std::array<float, 7> back;
    std::array<float, 7> belly;
    std::array<Point, 7> tail;
    std::array<Point, 5> top_fin;
    std::array<Point, 4> low_fin;
};

// Like a clownfish: sturdy, with a round tail.
constexpr Shape Sturdy = {
    {0.03F, 0.33F, 0.53F, 0.60F, 0.50F, 0.30F, 0.17F},
    {-0.05F, -0.30F, -0.48F, -0.55F, -0.45F, -0.27F, -0.15F},
    {{{-0.70F, 0.14F},
      {-1.05F, 0.44F},
      {-1.38F, 0.46F},
      {-1.46F, 0.0F},
      {-1.38F, -0.46F},
      {-1.05F, -0.44F},
      {-0.70F, -0.14F}}},
    {{{0.40F, 0.45F}, {0.18F, 0.84F}, {-0.18F, 0.76F}, {-0.50F, 0.62F}, {-0.52F, 0.22F}}},
    {{{-0.02F, -0.45F}, {-0.20F, -0.80F}, {-0.52F, -0.62F}, {-0.52F, -0.20F}}},
};

// Like a goldfish: a round belly and a veil.
constexpr Shape Veil = {
    {0.03F, 0.36F, 0.60F, 0.66F, 0.52F, 0.30F, 0.16F},
    {-0.06F, -0.38F, -0.62F, -0.70F, -0.56F, -0.30F, -0.14F},
    {{{-0.68F, 0.14F},
      {-1.08F, 0.60F},
      {-1.62F, 0.70F},
      {-1.30F, 0.04F},
      {-1.60F, -0.66F},
      {-1.06F, -0.56F},
      {-0.68F, -0.14F}}},
    {{{0.36F, 0.50F}, {0.12F, 1.02F}, {-0.26F, 1.00F}, {-0.52F, 0.74F}, {-0.46F, 0.26F}}},
    {{{-0.14F, -0.52F}, {-0.42F, -0.98F}, {-0.72F, -0.84F}, {-0.56F, -0.22F}}},
};

// Like an angelfish: tall, with long fins.
constexpr Shape Tall = {
    {0.03F, 0.30F, 0.62F, 0.80F, 0.66F, 0.34F, 0.15F},
    {-0.05F, -0.28F, -0.58F, -0.76F, -0.64F, -0.32F, -0.13F},
    {{{-0.70F, 0.13F},
      {-1.02F, 0.42F},
      {-1.42F, 0.62F},
      {-1.22F, 0.0F},
      {-1.42F, -0.62F},
      {-1.02F, -0.42F},
      {-0.70F, -0.13F}}},
    {{{0.32F, 0.66F}, {-0.06F, 1.12F}, {-0.62F, 1.42F}, {-0.46F, 0.90F}, {-0.48F, 0.32F}}},
    {{{0.12F, -0.68F}, {-0.34F, -1.14F}, {-0.72F, -1.32F}, {-0.48F, -0.30F}}},
};

// Like a tetra: slim and fast.
constexpr Shape Slim = {
    {0.02F, 0.25F, 0.40F, 0.44F, 0.35F, 0.22F, 0.13F},
    {-0.05F, -0.25F, -0.40F, -0.43F, -0.32F, -0.19F, -0.11F},
    {{{-0.70F, 0.12F},
      {-1.06F, 0.42F},
      {-1.52F, 0.64F},
      {-1.18F, 0.0F},
      {-1.52F, -0.64F},
      {-1.06F, -0.42F},
      {-0.70F, -0.12F}}},
    {{{0.22F, 0.36F}, {0.0F, 0.80F}, {-0.28F, 0.84F}, {-0.26F, 0.58F}, {-0.30F, 0.26F}}},
    {{{-0.10F, -0.34F}, {-0.32F, -0.68F}, {-0.56F, -0.66F}, {-0.50F, -0.16F}}},
};

// Like a puffer: a ball with small fins.
constexpr Shape Ball = {
    {0.06F, 0.46F, 0.70F, 0.76F, 0.62F, 0.34F, 0.15F},
    {-0.10F, -0.48F, -0.74F, -0.80F, -0.64F, -0.32F, -0.13F},
    {{{-0.70F, 0.12F},
      {-0.98F, 0.34F},
      {-1.24F, 0.36F},
      {-1.30F, 0.0F},
      {-1.24F, -0.36F},
      {-0.98F, -0.34F},
      {-0.70F, -0.12F}}},
    {{{-0.04F, 0.66F}, {-0.22F, 0.98F}, {-0.48F, 0.92F}, {-0.56F, 0.66F}, {-0.46F, 0.30F}}},
    {{{-0.26F, -0.56F}, {-0.42F, -0.88F}, {-0.66F, -0.72F}, {-0.54F, -0.24F}}},
};

struct Dress {
    const Shape* shape;
    std::uint32_t body;
    std::uint32_t fins;
    std::uint32_t marks;
    Pattern pattern;
    Extra extra = Extra::None;
};

constexpr std::array<Dress, OwnFish + gone_fishing::AllFish.size()> Dresses = {{
    {&Sturdy, 0xFF9F57, 0xF67F45, 0xFFF8EC, Pattern::Bands},
    {&Veil, 0xF9A9C0, 0xF7C3D3, 0xF08FAD, Pattern::Scales},
    {&Tall, 0xFFD96E, 0xF7B940, 0x6D97D6, Pattern::Bands},
    {&Slim, 0xB7A2EE, 0x9A82DC, 0x7FE0EA, Pattern::Line},
    {&Ball, 0x8FDDBB, 0x5FC39C, 0x4FA886, Pattern::Spots},
    {&Slim, 0xC6D3D7, 0xA3B4BB, 0x8FA2AB, Pattern::Spots},
    {&Sturdy, 0xF9D467, 0xF2A755, 0xF2B94A, Pattern::Scales},
    {&Ball, 0xA8E6D3, 0x74C9B3, 0x6FC2AD, Pattern::Spots},
    {&Tall, 0xA9C8EE, 0x7FA9DC, 0x4F78BC, Pattern::Bands},
    {&Veil, 0xFBD0DA, 0xF7AFC0, 0xEE8FA3, Pattern::Scales},
    {&Sturdy, 0xD3B08D, 0xB08B69, 0xA98363, Pattern::Spots, Extra::Whiskers},
    {&Tall, 0xC3B1F0, 0x9C84DA, 0xFBE7A8, Pattern::Moon},
    {&Veil, 0xF6BF4A, 0xE59C38, 0xDB9430, Pattern::Scales, Extra::Crown},
}};

constexpr std::uint32_t mix(std::uint32_t from, std::uint32_t to, float part)
{
    std::uint32_t result = 0;
    for (const int shift : {16, 8, 0}) {
        const auto a = static_cast<float>((from >> shift) & 0xFFU);
        const auto b = static_cast<float>((to >> shift) & 0xFFU);
        result |= static_cast<std::uint32_t>(a + (b - a) * part + 0.5F) << shift;
    }
    return result;
}

template <typename Pixel>
void fillPixels(lgfx::LGFX_Sprite& canvas, const Polygon& polygon, std::uint32_t color)
{
    if (polygon.size() < 3) {
        return;
    }
    float left   = polygon[0].x;
    float right  = left;
    float top    = polygon[0].y;
    float bottom = top;
    for (std::size_t index = 1; index < polygon.size(); ++index) {
        left   = std::min(left, polygon[index].x);
        right  = std::max(right, polygon[index].x);
        top    = std::min(top, polygon[index].y);
        bottom = std::max(bottom, polygon[index].y);
    }
    const int width  = canvas.width();
    const int height = canvas.height();
    std::array<std::uint8_t, 320> cover;
    const int first = std::max(0, static_cast<int>(std::floor(left)));
    const int last  = std::min(width - 1, static_cast<int>(right));
    if (first > last || width > static_cast<int>(cover.size())) {
        return;
    }
    const int red    = static_cast<int>((color >> 16) & 0xFFU);
    const int green  = static_cast<int>((color >> 8) & 0xFFU);
    const int blue   = static_cast<int>(color & 0xFFU);
    auto* const rows = static_cast<Pixel*>(canvas.getBuffer());
    const int end    = std::min(height - 1, static_cast<int>(bottom));
    for (int y = std::max(0, static_cast<int>(std::floor(top))); y <= end; ++y) {
        if (!gfx::coverRow(polygon, y, cover.data(), last + 1)) {
            continue;
        }
        auto* const row = rows + static_cast<std::ptrdiff_t>(y) * width;
        for (int x = first; x <= last; ++x) {
            const int part = cover[static_cast<std::size_t>(x)];
            if (part == 0) {
                continue;
            }
            auto& pixel    = row[x];
            const auto add = [part](int under, int over) {
                return static_cast<std::uint8_t>(under + (over - under) * part / 255);
            };
            pixel = part >= 252 ? Pixel(static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
                                        static_cast<std::uint8_t>(blue))
                                : Pixel(add(pixel.R8(), red), add(pixel.G8(), green), add(pixel.B8(), blue));
        }
    }
}

void fill(lgfx::LGFX_Sprite& canvas, const Polygon& polygon, std::uint32_t color)
{
    // The display of the device swaps the bytes, the simulator does not.
    if ((canvas.getColorDepth() & lgfx::color_depth_t::nonswapped) != 0) {
        fillPixels<lgfx::rgb565_t>(canvas, polygon, color);
    } else {
        fillPixels<lgfx::swap565_t>(canvas, polygon, color);
    }
}

void fillCircle(lgfx::LGFX_Sprite& canvas, Point center, float radius, std::uint32_t color)
{
    constexpr int Corners = 14;
    Polygon circle;
    for (int corner = 0; corner < Corners; ++corner) {
        const float angle = 6.2831853F * static_cast<float>(corner) / Corners;
        circle.add({center.x + radius * std::cos(angle), center.y + radius * std::sin(angle)});
    }
    fill(canvas, circle, color);
}

void drawLine(lgfx::LGFX_Sprite& canvas, Point from, Point to, float width, std::uint32_t color)
{
    const float x      = to.x - from.x;
    const float y      = to.y - from.y;
    const float length = std::max(0.001F, std::hypot(x, y));
    const Point side   = {-y / length * width / 2.0F, x / length * width / 2.0F};
    Polygon line;
    line.add({from.x + side.x, from.y + side.y});
    line.add({to.x + side.x, to.y + side.y});
    line.add({to.x - side.x, to.y - side.y});
    line.add({from.x - side.x, from.y - side.y});
    fill(canvas, line, color);
}

float heightAt(const std::array<float, 7>& heights, float along)
{
    std::size_t index = 0;
    while (index + 2 < Stations.size() && along < Stations[index + 1]) {
        ++index;
    }
    const float part = (Stations[index] - along) / (Stations[index] - Stations[index + 1]);
    // Rounded like the outline.
    const float before = heights[index == 0 ? 0 : index - 1];
    const float after  = heights[std::min(index + 2, heights.size() - 1)];
    const float from   = heights[index];
    const float to     = heights[index + 1];
    const float bulge  = (from - before + to - after) * 0.5F;
    return from + (to - from) * part + bulge * part * (1.0F - part) * 0.5F;
}

class Painter {
public:
    Painter(lgfx::LGFX_Sprite& canvas, const Dress& dress, const FishPose& pose)
        : _canvas(canvas), _dress(dress), _shape(*dress.shape), _pose(pose)
    {
    }

    void draw() const
    {
        drawFins();
        drawBody();
        drawFace();
        drawExtra();
    }

private:
    Point at(float along, float up) const
    {
        return {_pose.center.x + _pose.along.x * along + _pose.up.x * up,
                _pose.center.y + _pose.along.y * along + _pose.up.y * up};
    }

    void outlined(const Polygon& polygon, std::uint32_t color) const
    {
        fill(_canvas, polygon.grown(Border), Ink);
        fill(_canvas, polygon, color);
    }

    // The tail bends more towards its end, a little later than its root.
    Point tailAt(Point point) const
    {
        const float back  = std::max(0.0F, -0.70F - point.x);
        const float beat  = std::sin(_pose.swing - back * 1.8F);
        const float along = -0.70F - back * (0.90F + 0.16F * beat);
        return at(along, point.y * (1.0F - 0.08F * beat) + back * 0.16F * std::cos(_pose.swing - back * 2.4F));
    }

    void drawFins() const
    {
        const std::uint32_t rays = mix(_dress.fins, Ink, 0.30F);
        Polygon tail;
        for (const auto& point : _shape.tail) {
            tail.add(tailAt(point));
        }
        outlined(tail.smooth(), _dress.fins);
        for (const float up : {0.30F, 0.0F, -0.30F}) {
            drawLine(_canvas, tailAt({-0.92F, up * 0.55F}), tailAt({-1.18F, up}), 1.0F, rays);
        }

        // Long fins follow the water.
        const float wave = 0.06F * std::sin(_pose.swing * 0.5F);
        Polygon top;
        for (const auto& point : _shape.top_fin) {
            top.add(at(point.x + wave * point.y, point.y));
        }
        outlined(top.smooth(), _dress.fins);
        Polygon low;
        for (const auto& point : _shape.low_fin) {
            low.add(at(point.x - wave * point.y, point.y));
        }
        outlined(low.smooth(), _dress.fins);
        for (const float along : {0.02F, -0.22F}) {
            const float up = heightAt(_shape.back, along);
            drawLine(_canvas, at(along, up), at(along - 0.10F, up + 0.24F), 1.0F, rays);
        }
    }

    // A slice of the body between two lines, bent like its side.
    Polygon slice(float front, float back, float bend) const
    {
        constexpr int Parts = 5;
        Polygon polygon;
        const auto edge = [&](float along, int part) {
            const float height = static_cast<float>(part) / Parts;
            const float place  = along + bend * 4.0F * height * (1.0F - height);
            const float top    = heightAt(_shape.back, place);
            const float bottom = heightAt(_shape.belly, place);
            polygon.add(at(place, bottom + (top - bottom) * height));
        };
        for (int part = 0; part <= Parts; ++part) {
            edge(front, part);
        }
        for (int part = Parts; part >= 0; --part) {
            edge(back, part);
        }
        return polygon;
    }

    void drawBody() const
    {
        constexpr int Parts = 14;
        const auto along    = [](int part) { return 0.99F - 1.78F * static_cast<float>(part) / Parts; };
        Polygon body;
        for (int part = 0; part <= Parts; ++part) {
            body.add(at(along(part), heightAt(_shape.back, along(part))));
        }
        for (int part = Parts; part >= 0; --part) {
            body.add(at(along(part), heightAt(_shape.belly, along(part))));
        }
        outlined(body, _dress.body);

        // The belly is lighter.
        Polygon belly;
        for (int part = 0; part <= Parts; ++part) {
            const float bottom = heightAt(_shape.belly, along(part));
            const float top    = heightAt(_shape.back, along(part));
            belly.add(at(along(part), bottom + (top - bottom) * 0.34F));
        }
        for (int part = Parts; part >= 0; --part) {
            belly.add(at(along(part), heightAt(_shape.belly, along(part))));
        }
        fill(_canvas, belly, mix(_dress.body, White, 0.48F));
        drawPattern();

        // Light from above.
        const std::uint32_t light = mix(_dress.body, White, 0.55F);
        const auto shine          = [&](float x) { return at(x, heightAt(_shape.back, x) - 0.13F); };
        drawLine(_canvas, shine(0.42F), shine(0.22F), 1.6F, light);
        drawLine(_canvas, shine(0.22F), shine(0.04F), 1.4F, light);
    }

    void drawPattern() const
    {
        const float size = _pose.size;
        switch (_dress.pattern) {
            case Pattern::Bands:
                fill(_canvas, slice(0.22F, 0.02F, 0.08F), _dress.marks);
                fill(_canvas, slice(-0.28F, -0.44F, 0.06F), _dress.marks);
                break;
            case Pattern::Line: {
                Polygon line;
                line.add(at(0.42F, 0.16F));
                line.add(at(-0.10F, 0.22F));
                line.add(at(-0.72F, 0.07F));
                line.add(at(-0.72F, -0.03F));
                line.add(at(-0.10F, 0.05F));
                line.add(at(0.42F, 0.04F));
                fill(_canvas, line, _dress.marks);
                break;
            }
            case Pattern::Spots:
                for (const auto& [spot, radius] : {std::pair<Point, float>{{0.02F, 0.30F}, 0.10F},
                                                   {{-0.24F, 0.16F}, 0.08F},
                                                   {{-0.28F, 0.38F}, 0.06F},
                                                   {{-0.48F, 0.06F}, 0.06F}}) {
                    const float scale = heightAt(_shape.back, spot.x) / 0.60F;
                    fillCircle(_canvas, at(spot.x, spot.y * scale), std::max(0.9F, radius * size), _dress.marks);
                }
                break;
            case Pattern::Moon:
                fillCircle(_canvas, at(-0.20F, 0.26F), size * 0.28F, _dress.marks);
                fillCircle(_canvas, at(-0.08F, 0.34F), size * 0.23F, _dress.body);
                break;
            case Pattern::Scales:
                for (const auto& scale :
                     {Point{0.0F, 0.18F}, Point{-0.24F, 0.26F}, Point{-0.22F, -0.02F}, Point{-0.46F, 0.08F}}) {
                    const Point middle = at(scale.x - 0.09F, scale.y);
                    drawLine(_canvas, at(scale.x, scale.y + 0.11F), middle, 1.2F, _dress.marks);
                    drawLine(_canvas, middle, at(scale.x, scale.y - 0.11F), 1.2F, _dress.marks);
                }
                break;
            case Pattern::None:
                break;
        }
    }

    void drawFace() const
    {
        const float size = _pose.size;
        // The fin on the side beats.
        const float beat = 0.13F * std::sin(_pose.swing * 1.5F);
        Polygon fin;
        fin.add(at(0.16F, -0.08F));
        fin.add(at(-0.12F, -0.06F + beat * 0.5F));
        fin.add(at(-0.34F, -0.26F + beat));
        fin.add(at(-0.16F, -0.40F + beat * 0.6F));
        fin.add(at(0.10F, -0.24F));
        const Polygon curve = fin.smooth();
        fill(_canvas, curve.grown(1.0F), mix(_dress.fins, Ink, 0.55F));
        fill(_canvas, curve, _dress.fins);

        fillCircle(_canvas, at(0.40F, -0.20F), std::max(1.2F, size * 0.10F), mix(_dress.body, Cheek, 0.75F));
        // Wide eyes after a fright.
        const float eye    = std::max(2.3F, size * (0.18F + 0.05F * _pose.fear));
        const Point center = at(0.56F, 0.13F);
        fillCircle(_canvas, center, eye + 0.9F, Ink);
        fillCircle(_canvas, center, eye, White);
        const Point pupil = {center.x + _pose.along.x * 0.035F, center.y + _pose.along.y * 0.035F};
        fillCircle(_canvas, pupil, eye * 0.80F, Ink);
        // The light is above, however the fish looks.
        const Point glint = {pupil.x + _pose.up.x / size * eye * 0.28F + eye * 0.18F,
                             pupil.y + _pose.up.y / size * eye * 0.28F};
        fillCircle(_canvas, glint, std::max(0.8F, eye * 0.30F), White);
        if (_pose.fear > 0.4F) {
            fillCircle(_canvas, at(0.86F, -0.12F), std::max(1.1F, size * 0.08F), Ink);
            return;
        }
        drawLine(_canvas, at(0.90F, -0.12F), at(0.79F, -0.19F), 1.4F, Ink);
        drawLine(_canvas, at(0.79F, -0.19F), at(0.67F, -0.11F), 1.4F, Ink);
    }

    void drawExtra() const
    {
        if (_dress.extra == Extra::Whiskers) {
            const float wave = 0.06F * std::sin(_pose.swing);
            for (const float along : {0.62F, 0.88F}) {
                const Point middle = at(along + 0.06F, -0.46F);
                drawLine(_canvas, at(0.82F, -0.20F), middle, 1.4F, Ink);
                drawLine(_canvas, middle, at(along + 0.02F + wave, -0.74F), 1.1F, Ink);
            }
        } else if (_dress.extra == Extra::Crown) {
            Polygon crown;
            for (const auto& point :
                 {Point{0.30F, 0.60F}, Point{0.18F, 1.02F}, Point{0.36F, 0.84F}, Point{0.50F, 1.12F},
                  Point{0.62F, 0.80F}, Point{0.82F, 0.90F}, Point{0.72F, 0.50F}}) {
                crown.add(at(point.x, point.y));
            }
            outlined(crown, Gold);
        }
    }

    lgfx::LGFX_Sprite& _canvas;
    const Dress& _dress;
    const Shape& _shape;
    const FishPose& _pose;
};

}  // namespace

void drawFish(lgfx::LGFX_Sprite& canvas, int kind, const FishPose& pose)
{
    Painter(canvas, Dresses[static_cast<std::size_t>(kind) % Dresses.size()], pose).draw();
}

}  // namespace aquarium
