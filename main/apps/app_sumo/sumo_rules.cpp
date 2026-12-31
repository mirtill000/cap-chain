/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sumo_rules.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace sumo {

namespace {

constexpr float ReadySeconds  = 1.6F;
constexpr float FallenSeconds = 1.8F;
constexpr float WideSeconds   = 6.0F;
constexpr float ShrinkSeconds = 50.0F;
constexpr float FirstPlace    = 52.0F;
constexpr float Push          = 270.0F;
constexpr float Drag          = 1.15F;
constexpr float DashSpeed     = 175.0F;
constexpr float Bounce        = 0.95F;
constexpr float LeastBounce   = 50.0F;
constexpr float LoudBump      = 60.0F;
// The clocks of the two devices are not the same.
constexpr float DashPatience   = 0.35F;
constexpr float LeastPush      = 0.12F;
constexpr float StepsPerSecond = 60.0F;
constexpr float LongestTrip    = 16.0F;
constexpr float FarAway        = 36.0F;

// The kinds of news.
constexpr std::uint8_t DashNews = 1;
constexpr std::uint8_t FallNews = 2;

constexpr float PlaceUnits = 50.0F;
constexpr float SpeedUnits = 20.0F;

void put(Bytes& bytes, float value, float units)
{
    const auto number = static_cast<std::uint16_t>(
        static_cast<std::int16_t>(std::lround(std::clamp(value * units, -32000.0F, 32000.0F))));
    bytes.push_back(static_cast<std::uint8_t>(number & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>(number >> 8U));
}

float get(const Bytes& bytes, std::size_t place, float units)
{
    return static_cast<float>(static_cast<std::int16_t>(bytes[place] | bytes[place + 1] << 8U)) / units;
}

std::uint8_t part(float value)
{
    return static_cast<std::uint8_t>(static_cast<std::int8_t>(std::lround(std::clamp(value, -1.0F, 1.0F) * 100.0F)));
}

float part(std::uint8_t byte)
{
    return std::clamp(static_cast<float>(static_cast<std::int8_t>(byte)) / 100.0F, -1.0F, 1.0F);
}

// No faster along the diagonal.
Vector limited(Vector push)
{
    const float size = std::hypot(push.x, push.y);
    return size > 1.0F ? Vector{push.x / size, push.y / size} : push;
}

}  // namespace

void Rules::start(bool host)
{
    *this = Rules{};
    _host = host;
    newBout();
}

void Rules::newBout()
{
    ++_bout;
    _phase      = Phase::Ready;
    _seconds    = 0.0F;
    _marbles[0] = {{0.0F, FirstPlace}, {}};
    _marbles[1] = {{0.0F, -FirstPlace}, {}};
    _push       = {};
    _dash_wait  = {};
    _pushes     = {};
    _steps      = 0;
    _heard      = 0;
}

float Rules::table() const
{
    const float time = _phase == Phase::Fighting ? _seconds : 0.0F;
    return std::max(LastTable, FirstTable - (FirstTable - LastTable) *
                                                std::max(0.0F, (time - WideSeconds) / (ShrinkSeconds - WideSeconds)));
}

float Rules::dashCharge() const
{
    return std::clamp(1.0F - _dash_wait[0] / DashEverySeconds, 0.0F, 1.0F);
}

void Rules::launch(std::size_t index, Vector push)
{
    auto& marble = _marbles[index];
    if (std::hypot(push.x, push.y) < LeastPush) {
        push = {_marbles[1 - index].place.x - marble.place.x, _marbles[1 - index].place.y - marble.place.y};
    }
    const float size = std::max(0.001F, std::hypot(push.x, push.y));
    marble.speed.x += push.x / size * DashSpeed;
    marble.speed.y += push.y / size * DashSpeed;
    _dash_wait[index] = DashEverySeconds;
}

Vector Rules::delayed(Vector push)
{
    std::move_backward(_pushes.begin(), _pushes.end() - 1, _pushes.end());
    _pushes[0] = push;
    return _pushes[std::min(LongestWait - 1, static_cast<std::size_t>(std::lround(_round_trip / 2.0F)))];
}

int Rules::roundTrip() const
{
    return static_cast<int>(std::lround(_round_trip * 1000.0F / StepsPerSecond));
}

std::uint8_t Rules::move(float seconds)
{
    const float kept = std::exp(-Drag * seconds);
    for (std::size_t index = 0; index < 2; ++index) {
        auto& marble   = _marbles[index];
        marble.speed.x = (marble.speed.x + _push[index].x * Push * seconds) * kept;
        marble.speed.y = (marble.speed.y + _push[index].y * Push * seconds) * kept;
        marble.place.x += marble.speed.x * seconds;
        marble.place.y += marble.speed.y * seconds;
    }
    auto& one          = _marbles[0];
    auto& other        = _marbles[1];
    float across       = other.place.x - one.place.x;
    float down         = other.place.y - one.place.y;
    const float apart  = std::hypot(across, down);
    const float inside = 2.0F * MarbleRadius - apart;
    if (inside <= 0.0F) {
        return 0;
    }
    if (apart < 0.01F) {
        across = 0.0F;
        down   = -1.0F;
    } else {
        across /= apart;
        down /= apart;
    }
    one.place.x -= across * inside / 2.0F;
    one.place.y -= down * inside / 2.0F;
    other.place.x += across * inside / 2.0F;
    other.place.y += down * inside / 2.0F;
    // Equal weights: what counts is how fast they come together.
    const float closing = (one.speed.x - other.speed.x) * across + (one.speed.y - other.speed.y) * down;
    if (closing <= 0.0F) {
        return 0;
    }
    const float change = (closing + std::max(closing * Bounce, LeastBounce)) / 2.0F;
    one.speed.x -= across * change;
    one.speed.y -= down * change;
    other.speed.x += across * change;
    other.speed.y += down * change;
    _bump = closing;
    return closing > LoudBump ? Bump : 0;
}

std::uint8_t Rules::fall(bool mine)
{
    ++(mine ? _their_points : _points);
    _phase   = Phase::Fallen;
    _seconds = 0.0F;
    _i_fell  = mine;
    return mine ? Fell : Won;
}

std::uint8_t Rules::step(Vector push, bool dash, float seconds)
{
    if (_phase == Phase::Over) {
        return 0;
    }
    _seconds += seconds;
    if (_phase == Phase::Ready) {
        if (_seconds < ReadySeconds) {
            return 0;
        }
        _phase   = Phase::Fighting;
        _seconds = 0.0F;
        return Go;
    }
    if (_phase == Phase::Fallen) {
        // The one that fell goes on, out of the table.
        for (auto& marble : _marbles) {
            const bool gone  = &marble == &_marbles[_i_fell ? 0 : 1];
            const float slow = gone ? 1.0F : std::exp(-5.0F * seconds);
            marble.speed     = {marble.speed.x * slow, marble.speed.y * slow};
            marble.place.x += marble.speed.x * seconds;
            marble.place.y += marble.speed.y * seconds;
        }
        if (_seconds >= FallenSeconds) {
            if (_points >= PointsToWin || _their_points >= PointsToWin) {
                _phase = Phase::Over;
                return Ended;
            }
            newBout();
        }
        return 0;
    }

    std::uint8_t events = 0;
    _push[0]            = _host ? delayed(limited(push)) : limited(push);
    ++_steps;
    for (auto& wait : _dash_wait) {
        wait = std::max(0.0F, wait - seconds);
    }
    if (dash && _dash_wait[0] <= 0.0F) {
        launch(0, _push[0]);
        _news = Bytes{DashNews, static_cast<std::uint8_t>(_bout), part(_push[0].x), part(_push[0].y)};
        events |= Dashed;
    }
    events |= move(seconds);
    if (_host) {
        const float mine  = std::hypot(_marbles[0].place.x, _marbles[0].place.y);
        const float their = std::hypot(_marbles[1].place.x, _marbles[1].place.y);
        if (std::max(mine, their) > table()) {
            // Both out: the farther one.
            events |= fall(mine > their);
            Bytes news = {FallNews, static_cast<std::uint8_t>(_bout), static_cast<std::uint8_t>(_i_fell ? 1 : 0),
                          static_cast<std::uint8_t>(_points), static_cast<std::uint8_t>(_their_points)};
            _news      = std::move(news);
        }
    }
    return events;
}

std::optional<Bytes> Rules::takeNews()
{
    return std::exchange(_news, std::nullopt);
}

Bytes Rules::state() const
{
    Bytes bytes = {static_cast<std::uint8_t>(_bout)};
    if (!_host) {
        bytes.push_back(part(_push[0].x));
        bytes.push_back(part(_push[0].y));
        bytes.push_back(_heard);
        return bytes;
    }
    if (_phase != Phase::Fighting) {
        return {};
    }
    put(bytes, _seconds, SpeedUnits);
    for (const auto& marble : _marbles) {
        put(bytes, marble.place.x, PlaceUnits);
        put(bytes, marble.place.y, PlaceUnits);
        put(bytes, marble.speed.x, SpeedUnits);
        put(bytes, marble.speed.y, SpeedUnits);
    }
    bytes.push_back(part(_push[0].x));
    bytes.push_back(part(_push[0].y));
    bytes.push_back(_steps);
    bytes.push_back(static_cast<std::uint8_t>(std::lround(_round_trip * 10.0F)));
    return bytes;
}

std::uint8_t Rules::receive(const Bytes& news)
{
    if (_phase == Phase::Over || news.size() < 2 || news[1] != static_cast<std::uint8_t>(_bout)) {
        return 0;
    }
    if (news.size() == 4 && news[0] == DashNews) {
        if (_phase != Phase::Fighting || _dash_wait[1] > DashPatience) {
            return 0;
        }
        launch(1, {-part(news[2]), -part(news[3])});
        return TheyDash;
    }
    if (news.size() == 5 && news[0] == FallNews && !_host && _phase != Phase::Fallen) {
        const auto event = fall(news[2] == 0);
        _points          = news[4];
        _their_points    = news[3];
        return event;
    }
    return 0;
}

void Rules::receiveState(const Bytes& state)
{
    if (state.empty() || state[0] != static_cast<std::uint8_t>(_bout)) {
        return;
    }
    if (_host) {
        if (state.size() == 4 && _phase == Phase::Fighting) {
            const auto trip = static_cast<std::uint8_t>(_steps - state[3]);
            // Before the first state arrives there is nothing to measure.
            if (state[3] != 0 && trip <= 3 * static_cast<std::uint8_t>(LongestTrip)) {
                _round_trip += (std::min(LongestTrip, static_cast<float>(trip)) - _round_trip) * 0.05F;
            }
            _push[1] = limited({-part(state[1]), -part(state[2])});
        }
        return;
    }
    if (state.size() != 23 || _phase == Phase::Fallen || _phase == Phase::Over) {
        return;
    }
    // The host has already begun.
    _phase            = Phase::Fighting;
    _heard            = state[21];
    _round_trip       = std::min(LongestTrip, static_cast<float>(state[22]) / 10.0F);
    const float age   = _round_trip / 2.0F / StepsPerSecond;
    const float clock = get(state, 1, SpeedUnits) + age;
    _seconds += (clock - _seconds) * (std::abs(clock - _seconds) > 0.5F ? 1.0F : 0.2F);
    for (std::size_t index = 0; index < 2; ++index) {
        // The first one of the host is the second one here.
        const std::size_t from = 3 + (1 - index) * 8;
        const Vector speed     = {-get(state, from + 4, SpeedUnits), -get(state, from + 6, SpeedUnits)};
        const Vector place     = {-get(state, from, PlaceUnits) + speed.x * age,
                                  -get(state, from + 2, PlaceUnits) + speed.y * age};
        auto& marble           = _marbles[index];
        const float far        = std::hypot(place.x - marble.place.x, place.y - marble.place.y);
        // The own marble has already moved as the hand wants: the host knows it a little later.
        const float trust = far > FarAway ? 1.0F : (index == 0 ? 0.18F : 0.4F);
        marble.place.x += (place.x - marble.place.x) * trust;
        marble.place.y += (place.y - marble.place.y) * trust;
        marble.speed.x += (speed.x - marble.speed.x) * trust;
        marble.speed.y += (speed.y - marble.speed.y) * trust;
    }
    _push[1] = limited({-part(state[19]), -part(state[20])});
}

}  // namespace sumo
