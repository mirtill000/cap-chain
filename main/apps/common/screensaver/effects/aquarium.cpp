/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "aquarium.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace aquarium {

namespace {

constexpr float Degrees = 57.29578F;

// Below, the device lies flat and gravity does not say where up is.
constexpr float FlatForce    = 0.12F;
constexpr float UprightForce = 0.35F;
// How fast the world finds its up again, for each second.
constexpr float UprightRate = 7.0F;
constexpr float FlatRate    = 0.6F;

// The water stays still in a glass that turns, but only up to here, in degrees per second. A glass that is shaken holds
// it more: otherwise everything would jump from one side of the screen to the other, too fast to be seen.
constexpr float TurningLimit = 320.0F;
constexpr float ShakingLimit = 70.0F;
constexpr float FullShaking  = 260.0F;
constexpr float ShakeRate    = 6.0F;

// The glass drags the water along when it turns.
constexpr float SlopeForTurn = 0.0009F;
// Lying flat, little of the gravity keeps the surface down.
constexpr float LeastWeight = 0.6F;
constexpr float Breeze      = 9.0F;
constexpr float TurnShake   = 0.05F;
constexpr float JoltShake   = 60.0F;

// Speed of the surface that throws drops, and what brings them back.
constexpr float SplashSpeed = 135.0F;
constexpr float DropWeight  = 620.0F;
constexpr float DropsRate   = 12.0F;

// Fish are heavier than bubbles: the water carries them less.
constexpr float FishDrift = 0.8F;
// They follow the water with a delay.
constexpr float CarryRate = 9.0F;
// A pendulum: the body is lighter on its back.
constexpr float RightingForce = 30.0F;
constexpr float RollLoss      = 4.5F;
constexpr float LargestRoll   = 1.0F;
// Fastest push back from a surface that comes down.
constexpr float PushDown = 170.0F;

constexpr float FizzSpeed  = 75.0F;
constexpr float FizzRate   = 9.0F;
constexpr float GrainFall  = 15.0F;
constexpr float GrainSpeed = 52.0F;

constexpr float FrightForce = 0.55F;
constexpr float FrightTurn  = 260.0F;
constexpr float CalmSpeed   = 20.0F;
constexpr float FearSpeed   = 105.0F;

// Fish that come too near make room.
constexpr float Room      = 1.9F;
constexpr float RoomForce = 34.0F;
// Those that flee are faster, and must not hide each other.
constexpr float FearForce = 150.0F;

// The fins are longer than the body, in half lengths.
constexpr float TopFin = 1.45F;
constexpr float LowFin = 1.25F;

constexpr float CrabReach = 62.0F;
constexpr float CrabSpeed = 16.0F;

// From 0, lying on a table that is never quite level, to 1.
float uprightness(const Vector& up)
{
    return std::clamp((std::hypot(up.x, up.y) - FlatForce) / (UprightForce - FlatForce), 0.0F, 1.0F);
}

float turned(float degrees)
{
    return degrees - 360.0F * std::floor((degrees + 180.0F) / 360.0F);
}

// The same up to a part of the limit, then never above it.
float limited(float value, float limit)
{
    const float knee = 0.6F * limit;
    const float size = std::abs(value);
    if (size <= knee) {
        return value;
    }
    const float rest = limit - knee;
    return std::copysign(knee + rest * std::tanh((size - knee) / rest), value);
}

float follow(float value, float target, float rate, float seconds)
{
    return target + (value - target) * std::exp(-rate * seconds);
}

}  // namespace

Aquarium::Aquarium(std::uint32_t seed, const std::vector<Guest>& guests) : _random(seed)
{
    constexpr std::array<float, 5> Sizes = {19.0F, 16.0F, 16.0F, 14.0F, 13.0F};
    _fish.resize(std::clamp(guests.size(), Sizes.size(), MaximumFish));
    for (std::size_t index = 0; index < _fish.size(); ++index) {
        auto& fish = _fish[index];
        // The guests that do not fit stay in the lake.
        const bool guest = index < guests.size();
        fish.kind        = guest ? guests[index].kind : static_cast<int>(index);
        fish.size        = guest ? guests[index].size : Sizes[index];
        chooseGoal(fish);
        fish.place  = fish.goal;
        fish.swing  = _random.between(0.0F, 6.0F);
        fish.stroke = _random.between(0.0F, 6.0F);
        chooseGoal(fish);
        fish.facing = fish.goal.x > fish.place.x ? 1.0F : -1.0F;
    }
    for (auto& bubble : _bubbles) {
        place(bubble, true);
    }
    for (auto& grain : _grains) {
        grain.place.x = _random.between(-104.0F, 104.0F);
    }
    _crab.pause = 2.0F;
}

float Aquarium::surface(float x) const
{
    return _level + _water.height(x * _narrowness);
}

float Aquarium::floor(float x) const
{
    return Floor + 5.0F * std::sin(x * 0.028F + 0.8F) + 2.0F * std::sin(x * 0.065F);
}

void Aquarium::step(float seconds, const Motion& motion)
{
    _time += seconds;
    turn(seconds, motion);
    moveWater(seconds, motion);
    const float jolt = std::max(0.0F, std::abs(motion.force - 1.0F) - 0.25F);
    _stir            = std::max(follow(_stir, 0.0F, 1.6F, seconds),
                                std::clamp(std::max(jolt, (_shaking - 60.0F) / FullShaking), 0.0F, 1.0F));
    splash(seconds);
    const bool fright = std::abs(motion.force - 1.0F) > FrightForce || std::abs(motion.turn) > FrightTurn;
    for (auto& fish : _fish) {
        if (fright && fish.fear < 0.5F) {
            // While it goes on they keep together, without turning around each time.
            const bool calm = fish.fear <= 0.0F;
            fish.fear       = 1.0F;
            if (calm) {
                chooseGoal(fish);
            }
        }
        swim(fish, seconds);
    }
    for (std::size_t first = 0; first < _fish.size(); ++first) {
        for (std::size_t second = first + 1; second < _fish.size(); ++second) {
            makeRoom(_fish[first], _fish[second], seconds);
        }
    }
    for (auto& bubble : _bubbles) {
        rise(bubble, seconds);
    }
    for (auto& drop : _drops) {
        fly(drop, seconds);
    }
    for (auto& fizz : _fizz) {
        foam(fizz, seconds);
    }
    for (auto& grain : _grains) {
        sink(grain, seconds);
    }
    walk(seconds);
}

// Between the sand and the surface, which can come down on the fish.
float Aquarium::depth(const Fish& fish, float seconds) const
{
    const float lowest  = Floor + 8.0F + LowFin * fish.size;
    const float highest = Surface - 4.0F - TopFin * fish.size;
    const float below   = std::max(lowest, std::min(highest, surface(fish.place.x) - 4.0F - TopFin * fish.size));
    const float y       = std::clamp(fish.place.y, lowest, highest);
    // A wave pushes them down, they do not jump: for a moment the back is out of the water.
    return y > below ? std::max(below, y - PushDown * seconds) : y;
}

void Aquarium::turn(float seconds, const Motion& motion)
{
    // The water stays still while the glass turns around it, then gravity brings it down.
    _turning           = follow(_turning, motion.turn, ShakeRate, seconds);
    _shaking           = follow(_shaking, std::abs(motion.turn), ShakeRate, seconds);
    const float shake  = std::clamp((_shaking - std::abs(_turning)) / FullShaking, 0.0F, 1.0F);
    const float weight = uprightness(motion.up);
    // Lying flat it slowly turns towards who looks at it.
    const float target = weight > 0.0F ? std::atan2(motion.up.x, -motion.up.y) * Degrees : 0.0F;
    const float rate   = FlatRate + (UprightRate - FlatRate) * weight;
    const float free   = _angle - motion.turn * seconds;
    const float wanted = turned(free + turned(target - free) * (1.0F - std::exp(-rate * seconds)) - _angle) / seconds;
    const float speed  = limited(wanted, TurningLimit + (ShakingLimit - TurningLimit) * shake);
    _drag              = wanted - speed;
    _angle             = turned(_angle + speed * seconds);
    _level             = levelAt(_angle, Surface);
    _narrowness        = std::max(std::abs(std::sin(_angle / Degrees)), std::abs(std::cos(_angle / Degrees)));
}

void Aquarium::moveWater(float seconds, const Motion& motion)
{
    // The surface lies across everything that pulls, gravity and the hand, seen from the world.
    const float sine   = std::sin(_angle / Degrees);
    const float cosine = std::cos(_angle / Degrees);
    const float held   = uprightness(motion.up);
    const Vector pull  = {motion.up.x * held + motion.push.x, motion.up.y * held + motion.push.y};
    const float side   = pull.x * cosine + pull.y * sine;
    const float weight = std::max(LeastWeight, pull.x * sine - pull.y * cosine);
    const float turn   = std::clamp(motion.turn, -300.0F, 300.0F);
    _water.step(seconds, turn * SlopeForTurn - side / weight);

    const float jolt = std::max(0.0F, std::abs(motion.force - 1.0F) - 0.1F);
    _water.shake(Breeze + std::min(300.0F, std::abs(turn)) * TurnShake + std::min(1.5F, jolt) * JoltShake, seconds,
                 _random);
}

void Aquarium::splash(float seconds)
{
    for (auto& drop : _drops) {
        if (drop.radius > 0.0F) {
            continue;
        }
        // One place for each free drop: more waves, more drops.
        const float x     = _random.between(-Water::Width / 2.0F, Water::Width / 2.0F);
        const float speed = _water.rise(x * _narrowness);
        if (speed > SplashSpeed && _random.part() < DropsRate * seconds) {
            drop.place  = {x, surface(x) + 1.0F};
            drop.speed  = {_random.between(-34.0F, 34.0F) + current(x, Surface).x * 0.5F,
                           speed * _random.between(0.7F, 1.1F)};
            drop.radius = _random.between(1.8F, 3.4F);
        }
        // The others wait for the next frame.
    }
}

void Aquarium::fly(Drop& drop, float seconds)
{
    if (drop.radius <= 0.0F) {
        return;
    }
    drop.speed.y -= DropWeight * seconds;
    drop.place.x += drop.speed.x * seconds;
    drop.place.y += drop.speed.y * seconds;
    if (drop.speed.y < 0.0F && drop.place.y <= surface(drop.place.x)) {
        _water.disturb(drop.place.x * _narrowness, -9.0F * drop.radius, 6.0F);
        drop.radius = 0.0F;
    }
}

void Aquarium::foam(Fizz& fizz, float seconds)
{
    if (fizz.radius <= 0.0F) {
        // Where the surface moves fast, up or down.
        const float x = _random.between(-Water::Width / 2.0F, Water::Width / 2.0F);
        if (std::abs(_water.rise(x * _narrowness)) > FizzSpeed && _random.part() < FizzRate * seconds) {
            fizz.radius = _random.between(1.0F, 2.4F);
            fizz.place  = {x, surface(x) - _random.between(5.0F, 12.0F + 26.0F * _stir)};
        }
        return;
    }
    const Vector drift = current(fizz.place.x, fizz.place.y);
    fizz.place.x += drift.x * seconds;
    fizz.place.y += (drift.y + 15.0F * std::sqrt(fizz.radius)) * seconds;
    if (fizz.place.y > surface(fizz.place.x) - fizz.radius || std::abs(fizz.place.x) > Water::Width) {
        fizz.radius = 0.0F;
    }
}

void Aquarium::sink(Grain& grain, float seconds)
{
    if (!grain.afloat) {
        if (_stir > 0.35F && _random.part() < 4.0F * _stir * seconds) {
            grain.afloat  = true;
            grain.place.y = floor(grain.place.x);
            grain.speed   = {_random.between(-26.0F, 26.0F), GrainSpeed * _stir * _random.between(0.5F, 1.0F)};
        }
        return;
    }
    // The water stops them at once, then they fall slowly.
    grain.speed.x      = follow(grain.speed.x, 0.0F, 1.2F, seconds);
    grain.speed.y      = follow(grain.speed.y, -GrainFall, 1.2F, seconds);
    const Vector drift = current(grain.place.x, grain.place.y);
    grain.place.x      = std::clamp(grain.place.x + (grain.speed.x + drift.x) * seconds, -108.0F, 108.0F);
    grain.place.y += (grain.speed.y + drift.y) * seconds;
    grain.place.y = std::min(grain.place.y, surface(grain.place.x) - 6.0F);
    grain.afloat  = grain.place.y > floor(grain.place.x);
}

void Aquarium::chooseGoal(Fish& fish)
{
    if (fish.fear > 0.0F) {
        // Together, in the middle.
        fish.goal     = {_random.between(-60.0F, 60.0F), _random.between(-38.0F, 26.0F)};
        fish.patience = _random.between(1.5F, 3.0F);
        return;
    }
    const float top    = Surface - 10.0F - TopFin * fish.size;
    const float bottom = Floor + 18.0F + LowFin * fish.size;
    // A visible stretch of water, not only a turn on the spot.
    for (int attempt = 0; attempt < 8; ++attempt) {
        fish.goal          = {_random.between(-86.0F, 86.0F), _random.between(bottom, top)};
        const float x      = fish.goal.x - fish.place.x;
        const bool visible = std::hypot(fish.goal.x, fish.goal.y) < Reach - fish.size;
        if (visible && std::abs(x) > 45.0F) {
            break;
        }
    }
    fish.goal.x   = std::clamp(fish.goal.x, -76.0F, 76.0F);
    fish.patience = _random.between(5.0F, 11.0F);
}

void Aquarium::swim(Fish& fish, float seconds)
{
    fish.patience -= seconds;
    const Vector way     = {fish.goal.x - fish.place.x, fish.goal.y - fish.place.y};
    const float distance = std::hypot(way.x, way.y);
    if (distance < 8.0F || fish.patience <= 0.0F) {
        chooseGoal(fish);
    }
    fish.fear           = std::max(0.0F, fish.fear - seconds * 0.7F);
    const float pace    = CalmSpeed * (1.2F - fish.size * 0.015F) + (FearSpeed - CalmSpeed) * fish.fear;
    fish.stroke         = std::fmod(fish.stroke + (1.5F + 4.0F * fish.fear) * seconds, 6.2831853F);
    const float effort  = 0.65F + 0.85F * std::max(0.0F, std::sin(fish.stroke));
    const float wanted  = pace * effort / std::max(distance, 1.0F);
    const float agility = 1.4F + 5.0F * fish.fear;
    fish.speed.x        = follow(fish.speed.x, way.x * wanted, agility, seconds);
    fish.speed.y        = follow(fish.speed.y, way.y * wanted * 0.7F, agility, seconds);
    const Vector drift  = current(fish.place.x, fish.place.y);
    fish.carried.x      = follow(fish.carried.x, drift.x * FishDrift, CarryRate, seconds);
    fish.carried.y      = follow(fish.carried.y, drift.y * FishDrift, CarryRate, seconds);
    fish.place.x += (fish.speed.x + fish.carried.x) * seconds;
    fish.place.y += (fish.speed.y + fish.carried.y) * seconds;
    fish.place.x = std::clamp(fish.place.x, -92.0F, 92.0F);
    fish.place.y = depth(fish, seconds);
    tumble(fish, seconds);
    // One that hurries just below the surface lifts it.
    const float pace_now = std::hypot(fish.speed.x, fish.speed.y);
    const float below    = surface(fish.place.x) - fish.place.y - TopFin * fish.size;
    if (pace_now > 1.6F * CalmSpeed && below < 14.0F) {
        _water.disturb(fish.place.x * _narrowness,
                       pace_now * fish.size * 0.12F * seconds * (1.0F - below / 14.0F) * 10.0F, fish.size * 0.6F);
    }
    if (std::abs(fish.speed.x) > 3.0F) {
        fish.facing = follow(fish.facing, fish.speed.x > 0.0F ? 1.0F : -1.0F, 6.0F, seconds);
    }
    // The tail works during the strokes.
    const float beat = 2.5F + 0.08F * std::hypot(fish.speed.x, fish.speed.y) + 0.11F * pace * effort;
    fish.swing       = std::fmod(fish.swing + beat * seconds, 6.2831853F);
}

void Aquarium::tumble(Fish& fish, float seconds) const
{
    // The water above goes faster than that below, and the glass takes all with it.
    const float shear =
        current(fish.place.x, fish.place.y + fish.size).x - current(fish.place.x, fish.place.y - fish.size).x;
    const float around = -shear / (2.0F * fish.size) - std::clamp(_drag, -900.0F, 900.0F) / Degrees * 0.35F;
    const float force  = RollLoss * (around - fish.roll_speed) - RightingForce * std::sin(fish.roll);
    fish.roll_speed += force * seconds;
    fish.roll += fish.roll_speed * seconds;
    if (std::abs(fish.roll) > LargestRoll) {
        fish.roll       = std::copysign(LargestRoll, fish.roll);
        fish.roll_speed = 0.0F;
    }
}

void Aquarium::makeRoom(Fish& first, Fish& second, float seconds) const
{
    const Vector way     = {second.place.x - first.place.x, second.place.y - first.place.y};
    const float distance = std::max(1.0F, std::hypot(way.x, way.y));
    const float room     = Room * (first.size + second.size);
    if (distance >= room) {
        return;
    }
    const float force = RoomForce + FearForce * std::max(first.fear, second.fear);
    const float push  = force * (1.0F - distance / room) * seconds;
    // More up and down: they swim to the sides.
    const Vector move = {way.x / distance * push * 0.7F, (way.y >= 0.0F ? 1.0F : -1.0F) * push};
    for (auto& [fish, sign] : {std::pair<Fish&, float>{first, -1.0F}, {second, 1.0F}}) {
        fish.place.x = std::clamp(fish.place.x + sign * move.x, -92.0F, 92.0F);
        fish.place.y += sign * move.y;
        fish.place.y = depth(fish, seconds);
    }
}

void Aquarium::place(Bubble& bubble, bool anywhere)
{
    bubble.radius  = _random.between(2.0F, 5.0F);
    bubble.phase   = _random.between(0.0F, 6.0F);
    bubble.place.x = _random.between(-88.0F, 88.0F);
    bubble.place.y = floor(bubble.place.x) - (anywhere ? 0.0F : _random.between(0.0F, 90.0F));
    if (anywhere) {
        bubble.place.y = _random.between(Floor, Surface);
    }
}

void Aquarium::rise(Bubble& bubble, float seconds)
{
    // Large ones are faster, all sway a little and go with the water.
    const float speed  = 19.0F * std::sqrt(bubble.radius);
    const Vector drift = bubble.place.y > Floor ? current(bubble.place.x, bubble.place.y) : Vector{};
    const float up     = (speed + drift.y) * seconds;
    bubble.place.x += (std::cos(_time * 5.0F + bubble.phase) * (4.0F + 2.0F * bubble.radius) + drift.x) * seconds;
    bubble.place.x = std::clamp(bubble.place.x, -Water::Width / 2.0F, Water::Width / 2.0F);
    bubble.place.y += up;
    // Less water above, less pressure.
    if (bubble.place.y > Floor) {
        bubble.radius *= 1.0F + 0.0016F * up;
    }
    if (bubble.place.y > surface(bubble.place.x) - bubble.radius) {
        _water.disturb(bubble.place.x * _narrowness, 7.0F * bubble.radius, 5.0F);
        place(bubble, false);
    }
}

void Aquarium::walk(float seconds)
{
    if (_stir > 0.5F) {
        // It holds on to the sand.
        _crab.moving = false;
        _crab.pause  = 1.5F;
        return;
    }
    if (!_crab.moving) {
        _crab.pause -= seconds;
        if (_crab.pause <= 0.0F) {
            _crab.goal   = _random.between(-CrabReach, CrabReach);
            _crab.moving = true;
        }
        return;
    }
    const float way  = _crab.goal - _crab.x;
    const float pace = CrabSpeed * seconds;
    _crab.steps      = std::fmod(_crab.steps + seconds * 14.0F, 6.2831853F);
    if (std::abs(way) <= pace) {
        _crab.x      = _crab.goal;
        _crab.moving = false;
        _crab.pause  = _random.between(2.0F, 7.0F);
        return;
    }
    _crab.x += way > 0.0F ? pace : -pace;
}

}  // namespace aquarium
