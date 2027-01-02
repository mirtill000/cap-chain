/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ghost_track.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace flight {

namespace {

constexpr char Mark[]         = {'G', 'H', 'O', '1'};
constexpr float AngleUnit     = 0.1F;
constexpr float HalfTurn      = 180.0F;
constexpr std::size_t Numbers = 5;

void put(std::string& bytes, std::uint32_t value, int count)
{
    for (int byte = 0; byte < count; ++byte) {
        bytes.push_back(static_cast<char>(value >> (8 * byte) & 0xFFU));
    }
}

std::uint32_t take(const std::string& bytes, std::size_t at, int count)
{
    std::uint32_t value = 0;
    for (int byte = 0; byte < count; ++byte) {
        value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(bytes[at + static_cast<std::size_t>(byte)]))
                 << (8 * byte);
    }
    return value;
}

// From -180 to 180.
float turned(float degrees)
{
    return std::remainder(degrees, 2.0F * HalfTurn);
}

}  // namespace

Track::Track(float unit) : _unit(unit)
{
    _samples.reserve(Most);
}

void Track::start(std::uint32_t seed)
{
    _seed  = seed;
    _score = 0;
    _wait  = 0.0F;
    _samples.clear();
}

std::int16_t Track::packed(float value, float unit) const
{
    return static_cast<std::int16_t>(std::lround(std::clamp(value / unit, -32000.0F, 32000.0F)));
}

void Track::add(const TrackPoint& point, float seconds)
{
    _wait -= seconds;
    if (_wait > 0.0F || _samples.size() >= Most) {
        return;
    }
    _wait += Every;
    _samples.push_back({packed(point.x, _unit), packed(point.y, _unit), packed(point.height, _unit),
                        packed(turned(point.angle), AngleUnit), packed(static_cast<float>(point.score), 1.0F)});
    if (_samples.size() == 1) {
        _wait = Every;
    }
}

TrackPoint Track::pointOf(const Sample& sample) const
{
    return {static_cast<float>(sample.x) * _unit, static_cast<float>(sample.y) * _unit,
            static_cast<float>(sample.height) * _unit, static_cast<float>(sample.angle) * AngleUnit, sample.score};
}

float Track::seconds() const
{
    return _samples.empty() ? 0.0F : static_cast<float>(_samples.size() - 1) * Every;
}

TrackPoint Track::last() const
{
    return _samples.empty() ? TrackPoint{} : pointOf(_samples.back());
}

std::optional<TrackPoint> Track::at(float seconds) const
{
    if (empty() || seconds < 0.0F || seconds > this->seconds()) {
        return std::nullopt;
    }
    const float place    = seconds / Every;
    const auto index     = std::min(static_cast<std::size_t>(place), _samples.size() - 2);
    const float part     = place - static_cast<float>(index);
    const TrackPoint one = pointOf(_samples[index]);
    const TrackPoint two = pointOf(_samples[index + 1]);
    return TrackPoint{one.x + (two.x - one.x) * part, one.y + (two.y - one.y) * part,
                      one.height + (two.height - one.height) * part,
                      turned(one.angle + turned(two.angle - one.angle) * part), one.score};
}

void Track::swap(Track& other)
{
    std::swap(_unit, other._unit);
    std::swap(_seed, other._seed);
    std::swap(_score, other._score);
    std::swap(_wait, other._wait);
    _samples.swap(other._samples);
}

std::string Track::save() const
{
    std::string bytes(Mark, sizeof(Mark));
    bytes.reserve(Header + _samples.size() * Size);
    put(bytes, _seed, 4);
    put(bytes, static_cast<std::uint32_t>(_score), 4);
    put(bytes, static_cast<std::uint32_t>(_samples.size()), 4);
    for (const auto& sample : _samples) {
        for (const std::int16_t value : {sample.x, sample.y, sample.height, sample.angle, sample.score}) {
            put(bytes, static_cast<std::uint16_t>(value), 2);
        }
    }
    return bytes;
}

bool Track::load(const std::string& bytes)
{
    start(0);
    if (bytes.size() < Header || bytes.compare(0, sizeof(Mark), Mark, sizeof(Mark)) != 0) {
        return false;
    }
    const std::size_t count = take(bytes, 12, 4);
    if (count < 2 || count > Most || bytes.size() != Header + count * Size) {
        return false;
    }
    _seed  = take(bytes, 4, 4);
    _score = static_cast<int>(take(bytes, 8, 4));
    for (std::size_t index = 0; index < count; ++index) {
        std::int16_t values[Numbers] = {};
        for (std::size_t number = 0; number < Numbers; ++number) {
            values[number] = static_cast<std::int16_t>(take(bytes, Header + index * Size + number * 2, 2));
        }
        _samples.push_back({values[0], values[1], values[2], values[3], values[4]});
    }
    return true;
}

}  // namespace flight
