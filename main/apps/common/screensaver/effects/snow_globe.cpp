/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "snow_globe.h"

#include <algorithm>
#include <cmath>

namespace snow_globe {

namespace {

constexpr float FallSpeed  = 24.0F;
constexpr float Drag       = 2.6F;
constexpr float WhirlSpeed = 150.0F;
constexpr float WhirlCalm  = 0.42F;
// Beyond the weight, in g, and beyond a calm turn, in degrees per second.
constexpr float ShakeForce    = 0.25F;
constexpr float ShakeTurn     = 90.0F;
constexpr float WhirlForForce = 5.0F;
constexpr float WhirlForTurn  = 0.012F;
// Above this the snow leaves the ground.
constexpr float LiftWhirl = 0.25F;
// Then a flake falls again from above, so that it always snows a little.
constexpr float LongestRest = 16.0F;
// Lying flat the snow still comes down, slowly.
constexpr float FlatForce = 0.2F;

}  // namespace

SnowGlobe::SnowGlobe(std::uint32_t seed) : _random(seed)
{
    for (auto& flake : _flakes) {
        const float angle  = _random.between(0.0F, 6.2831853F);
        const float radius = Radius * std::sqrt(_random.part());
        flake.place        = {radius * std::cos(angle), radius * std::sin(angle)};
        flake.size         = _random.between(0.6F, 1.4F);
    }
    // It begins in the air, as after a shake.
    _whirl = 0.5F;
}

float SnowGlobe::ground(float x) const
{
    return 60.0F - 7.0F * _settled + 4.0F * std::sin(x * 0.045F + 0.6F) + 0.0009F * x * x;
}

void SnowGlobe::step(float seconds, const Motion& motion)
{
    _time += seconds;
    const float force = std::max(0.0F, std::abs(motion.force - 1.0F) - ShakeForce);
    const float turn  = std::max(0.0F, std::abs(motion.turn) - ShakeTurn);
    _whirl += (force * WhirlForForce + turn * WhirlForTurn) * seconds;
    _whirl = std::min(1.0F, _whirl * std::exp(-WhirlCalm * seconds));

    Vector down        = motion.down;
    const float weight = std::hypot(down.x, down.y);
    if (weight < FlatForce) {
        down = {0.0F, FlatForce};
    } else if (weight > 1.0F) {
        down = {down.x / weight, down.y / weight};
    }
    int resting = 0;
    for (auto& flake : _flakes) {
        fall(flake, seconds, down);
        resting += flake.resting ? 1 : 0;
    }
    const float settled = static_cast<float>(resting) / static_cast<float>(_flakes.size());
    _settled += (settled - _settled) * (1.0F - std::exp(-1.5F * seconds));
}

void SnowGlobe::fall(Flake& flake, float seconds, const Vector& down)
{
    const auto lands = [&down, this](const Vector& place) { return down.y > 0.15F && place.y >= ground(place.x); };
    if (flake.resting) {
        flake.rest += seconds;
        if (_whirl < LiftWhirl && flake.rest < LongestRest * flake.size &&
            lands({flake.place.x, flake.place.y + 3.0F})) {
            flake.place.y = std::max(flake.place.y, ground(flake.place.x));
            return;
        }
        flake.resting = false;
        flake.rest    = 0.0F;
        if (_whirl < LiftWhirl && down.y > 0.15F) {
            const float side = _random.between(-0.75F, 0.75F) * Radius;
            const float top  = 0.98F * std::sqrt(Radius * Radius - side * side);
            flake.place      = {side, -top};
            flake.speed      = {};
        }
    }

    // Around the center, with some disorder that is different for each flake. Back from the glass too.
    const float phase = flake.size * 40.0F;
    const float disorder =
        1.1F * std::sin(flake.place.y * 0.05F + _time * 2.3F + phase) - 0.7F * flake.place.x / Radius;
    const float other   = 1.1F * std::cos(flake.place.x * 0.06F - _time * 1.9F + phase) - 0.7F * flake.place.y / Radius;
    const float pace    = WhirlSpeed * _whirl;
    const float sway    = 5.0F * std::sin(_time * 1.4F + phase);
    const Vector wanted = {
        pace * (-flake.place.y / Radius + disorder) + down.x * FallSpeed * flake.size + sway * down.y,
        pace * (flake.place.x / Radius + other - 0.2F) + down.y * FallSpeed * flake.size - sway * down.x,
    };
    const float follow = 1.0F - std::exp(-Drag * seconds);
    flake.speed.x += (wanted.x - flake.speed.x) * follow;
    flake.speed.y += (wanted.y - flake.speed.y) * follow;
    flake.place.x += flake.speed.x * seconds;
    flake.place.y += flake.speed.y * seconds;

    // Along the glass.
    const float limit  = Radius - 2.0F;
    const float radius = std::hypot(flake.place.x, flake.place.y);
    if (radius > limit) {
        flake.place = {flake.place.x * limit / radius, flake.place.y * limit / radius};
    }
    if (lands(flake.place)) {
        flake.place.y = ground(flake.place.x);
        flake.speed   = {};
        flake.resting = _whirl < LiftWhirl;
        // They do not leave together.
        flake.rest = _random.between(-8.0F, 8.0F);
    }
}

}  // namespace snow_globe
