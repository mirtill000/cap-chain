/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "water.h"

#include <algorithm>
#include <cmath>

namespace aquarium {

namespace {

constexpr float Pi        = 3.1415927F;
constexpr float HalfWidth = Water::Width / 2.0F;
constexpr float Depth     = 144.0F;
// Pixels per second squared. A glass as large as a real aquarium: the longest wave takes a little more than a second.
constexpr float Gravity = 2500.0F;

// Lost for each second: along the glass, and inside the water by the short waves.
constexpr float WallLoss  = 0.32F;
constexpr float InnerLoss = 0.011F;
constexpr float BreakLoss = 5.0F;

constexpr float SteepestSlope  = 0.34F;
constexpr float HighestSum     = 34.0F;
constexpr float BreakingHeight = 30.0F;
// The others are too small to move anything below the surface.
constexpr std::size_t DeepModes = 6;

// What does not change of each wave.
struct Shape {
    float number    = 0.0F;
    float frequency = 0.0F;
    float loss      = 0.0F;
    // Of a surface that goes up by one pixel for each pixel.
    float slope = 0.0F;
};

std::array<Shape, Water::Modes> makeShapes()
{
    std::array<Shape, Water::Modes> shapes{};
    for (std::size_t index = 0; index < shapes.size(); ++index) {
        const auto order  = static_cast<float>(index + 1);
        auto& shape       = shapes[index];
        shape.number      = Pi * order / Water::Width;
        shape.frequency   = std::sqrt(Gravity * shape.number * std::tanh(shape.number * Depth));
        shape.loss        = WallLoss + InnerLoss * order * order;
        const bool uneven = index % 2 == 0;
        shape.slope       = uneven ? -4.0F * Water::Width / (Pi * Pi * order * order) : 0.0F;
    }
    return shapes;
}

const std::array<Shape, Water::Modes> Shapes = makeShapes();

// Calls the function with the cosine and the index of each wave, from the longest one.
template <typename Function>
void forCosines(float x, Function function)
{
    // Each cosine comes from the two before.
    const float first = std::cos(Pi * (x + HalfWidth) / Water::Width);
    float before      = 1.0F;
    float cosine      = first;
    for (std::size_t index = 0; index < Water::Modes; ++index) {
        function(cosine, index);
        const float next = 2.0F * first * cosine - before;
        before           = cosine;
        cosine           = next;
    }
}

}  // namespace

Water::Water() = default;

void Water::step(float seconds, float slope)
{
    slope       = std::clamp(slope, -SteepestSlope, SteepestSlope);
    float total = 0.0F;
    for (std::size_t index = 0; index < Modes; ++index) {
        auto& mode           = _modes[index];
        const auto& shape    = Shapes[index];
        const float rest     = slope * shape.slope;
        const float loss     = shape.loss + BreakLoss * _steepness;
        const float swinging = std::sqrt(std::max(1.0F, shape.frequency * shape.frequency - loss * loss));
        // The exact movement of a pendulum that slows down, for any time.
        const float away  = mode.height - rest;
        const float sine  = std::sin(swinging * seconds) / swinging;
        const float side  = std::cos(swinging * seconds);
        const float left  = std::exp(-loss * seconds);
        const float speed = mode.speed;
        mode.height       = rest + left * (away * side + (speed + loss * away) * sine);
        mode.speed        = left * (speed * side - (loss * speed + shape.frequency * shape.frequency * away) * sine);
        total += std::abs(mode.height);
    }
    // Higher ones would have broken.
    if (total > HighestSum) {
        for (auto& mode : _modes) {
            mode.height *= HighestSum / total;
            mode.speed *= HighestSum / total;
        }
    }
    _steepness = std::min(1.0F, total * total / (BreakingHeight * BreakingHeight));
}

void Water::disturb(float x, float speed, float width)
{
    const float amount = speed * 2.0F / Width * width * std::sqrt(2.0F * Pi);
    forCosines(std::clamp(x, -HalfWidth, HalfWidth), [&](float cosine, std::size_t index) {
        const float spread = Shapes[index].number * width;
        _modes[index].speed += amount * cosine * std::exp(-0.5F * spread * spread);
    });
}

void Water::shake(float strength, float seconds, motion_game::Random& random)
{
    const float amount = strength * std::sqrt(seconds);
    for (std::size_t index = 2; index < Modes; ++index) {
        _modes[index].speed += random.between(-amount, amount);
    }
}

float Water::height(float x) const
{
    float sum = 0.0F;
    forCosines(x, [&](float cosine, std::size_t index) { sum += cosine * _modes[index].height; });
    return sum;
}

float Water::rise(float x) const
{
    float sum = 0.0F;
    forCosines(x, [&](float cosine, std::size_t index) { sum += cosine * _modes[index].speed; });
    return sum;
}

Vector Water::current(float x, float above) const
{
    above = std::clamp(above, 0.0F, Depth);
    x     = std::clamp(x, -HalfWidth, HalfWidth);
    Vector current;
    for (std::size_t index = 0; index < DeepModes; ++index) {
        const float number = Shapes[index].number;
        const float phase  = number * (x + HalfWidth);
        // Hyperbolic sine and cosine, divided by the sine at the surface.
        const float up     = std::exp(number * (above - Depth));
        const float down   = std::exp(-number * (above + Depth));
        const float bottom = 1.0F - std::exp(-2.0F * number * Depth);
        current.x -= _modes[index].speed * std::sin(phase) * (up + down) / bottom;
        current.y += _modes[index].speed * std::cos(phase) * (up - down) / bottom;
    }
    return current;
}

float levelAt(float degrees, float upright)
{
    // The same after each quarter, and in both directions.
    const float quarter = std::abs(degrees - 90.0F * std::round(degrees / 90.0F)) * Pi / 180.0F;
    const float sine    = std::sin(quarter);
    const float cosine  = std::cos(quarter);
    // The air is a slice of the square as long as the line reaches both sides, then only a corner.
    if ((HalfWidth - upright) * cosine >= HalfWidth * sine) {
        return upright * cosine;
    }
    const float air = (HalfWidth - upright) * Water::Width;
    return HalfWidth * (cosine + sine) - std::sqrt(2.0F * sine * cosine * air);
}

}  // namespace aquarium
