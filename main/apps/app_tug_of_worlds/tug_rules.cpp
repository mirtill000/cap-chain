/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tug_rules.h"

#include <algorithm>
#include <apps/common/motion_game/random.h>
#include <cmath>
#include <utility>

namespace tug_of_worlds {

namespace {

constexpr float ReadySeconds   = 1.8F;
constexpr float DecidedSeconds = 2.6F;
constexpr float TopSpeed       = 92.0F;
constexpr float Response       = 3.2F;
// A large planet is slower, but not too much.
constexpr float Weight     = 0.38F;
constexpr float DashSpeed  = 2.1F;
constexpr float DashCost   = 0.94F;
constexpr float DashEvery  = 1.4F;
constexpr float Food       = 0.42F;
constexpr float Shrinking  = 0.88F;
constexpr float BackAfter  = 3.0F;
constexpr float Harmless   = 1.5F;
constexpr float CloseFrom  = 30.0F;
constexpr float FirstPlace = 190.0F;
constexpr float FarAway    = 60.0F;

// The kinds of news.
constexpr std::uint8_t AteNews   = 1;
constexpr std::uint8_t DashNews  = 2;
constexpr std::uint8_t GoneNews  = 3;
constexpr std::uint8_t PointNews = 4;

constexpr float PlaceUnits = 50.0F;
constexpr float SpeedUnits = 50.0F;
constexpr float TimeUnits  = 200.0F;
constexpr float SizeUnits  = 200.0F;

float distance(const Vector& one, const Vector& other)
{
    return std::hypot(one.x - other.x, one.y - other.y);
}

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

}  // namespace

void Rules::start(std::uint32_t seed, bool host)
{
    *this = Rules{};
    _seed = seed;
    _host = host;
    newBout();
}

void Rules::newBout()
{
    ++_bout;
    _phase     = Phase::Ready;
    _seconds   = 0.0F;
    _hurt      = 0.0F;
    _dash      = 0.0F;
    _dash_wait = 0.0F;
    _gone      = false;
    _mine      = {};
    _their     = {};
    // One on each side.
    _mine.place.x  = _host ? -FirstPlace : FirstPlace;
    _their.place.x = -_mine.place.x;
    for (std::size_t index = 0; index < BodyCount; ++index) {
        place(index, 0, -GrowSeconds - Harmless);
    }
}

void Rules::place(std::size_t index, std::uint8_t serial, float since)
{
    motion_game::Random random((_seed ^ static_cast<std::uint32_t>(_bout) * 0x9E3779B9U ^
                                static_cast<std::uint32_t>(index + 1) * 0x85EBCA6BU) +
                               serial * 0xC2B2AE35U);
    // The first numbers of two close seeds are close too.
    random.part();
    random.part();
    random.part();
    Body body;
    body.serial = serial;
    body.since  = since;
    // Each tenth has small, middle and large ones.
    const auto kind  = index % 10U;
    const float more = 1.0F + 0.3F * static_cast<float>(std::min<int>(serial, 5));
    body.radius      = (kind < 6U ? random.between(4.0F, 8.0F)
                                  : (kind < 9U ? random.between(9.0F, 16.0F) : random.between(18.0F, 27.0F))) *
                  more;
    const float reach = SpaceRadius - body.radius;
    const float angle = random.between(0.0F, 6.2831853F);
    const float away  = std::sqrt(random.part()) * reach;
    body.anchor       = {std::cos(angle) * away, std::sin(angle) * away};
    body.orbit        = random.between(4.0F, 16.0F);
    body.turn         = random.between(0.4F, 1.1F) * (random.part() < 0.5F ? -1.0F : 1.0F);
    body.phase        = random.between(0.0F, 6.2831853F);
    body.look         = static_cast<std::uint8_t>(random.part() * 11.99F);
    if (since < 0.0F) {
        // At the start nothing large is near the two planets.
        for (const float side : {-FirstPlace, FirstPlace}) {
            const float far = distance(body.anchor, {side, 0.0F});
            if (far < 75.0F && body.radius > FirstRadius * 0.9F) {
                body.radius = FirstRadius * 0.5F;
            }
        }
    }
    _bodies[index] = body;
}

Vector Rules::placeOf(const Body& body) const
{
    const float time  = _phase == Phase::Ready ? 0.0F : _seconds;
    const float angle = body.phase + body.turn * time;
    return {body.anchor.x + std::cos(angle) * body.orbit, body.anchor.y + std::sin(angle) * body.orbit};
}

float Rules::grown(const Body& body) const
{
    const float time = _phase == Phase::Ready ? 0.0F : _seconds;
    const Vector at  = placeOf(body);
    if (std::hypot(at.x, at.y) + body.radius > space() + 20.0F) {
        // The space has closed over it.
        return 0.0F;
    }
    return std::clamp((time - body.since) / GrowSeconds, 0.0F, 1.0F);
}

float Rules::space() const
{
    const float time = _phase == Phase::Ready ? 0.0F : std::min(_seconds, BoutSeconds);
    return SpaceRadius - (SpaceRadius - LastSpace) * std::max(0.0F, (time - CloseFrom) / (BoutSeconds - CloseFrom));
}

float Rules::secondsLeft() const
{
    return _phase == Phase::Playing ? std::max(0.0F, BoutSeconds - _seconds)
                                    : (_phase == Phase::Ready ? BoutSeconds : 0.0F);
}

bool Rules::canDash() const
{
    return _phase == Phase::Playing && _dash_wait <= 0.0F && _mine.radius * DashCost > LeastRadius;
}

void Rules::move(Vector tilt, float seconds)
{
    const float size = std::hypot(tilt.x, tilt.y);
    if (size > 1.0F) {
        tilt = {tilt.x / size, tilt.y / size};
    }
    const float top = TopSpeed * std::pow(FirstRadius / _mine.radius, Weight);
    if (_dash > 0.0F) {
        _mine.speed = {_dash_to.x * top * DashSpeed, _dash_to.y * top * DashSpeed};
    } else {
        const float change = std::min(1.0F, Response * seconds);
        _mine.speed.x += (tilt.x * top - _mine.speed.x) * change;
        _mine.speed.y += (tilt.y * top - _mine.speed.y) * change;
    }
    _mine.place.x += _mine.speed.x * seconds;
    _mine.place.y += _mine.speed.y * seconds;
    const float away  = std::hypot(_mine.place.x, _mine.place.y);
    const float limit = std::max(1.0F, space() - _mine.radius);
    if (away > limit) {
        _mine.place = {_mine.place.x / away * limit, _mine.place.y / away * limit};
    }
}

std::uint16_t Rules::eat()
{
    std::uint16_t events = 0;
    for (std::size_t index = 0; index < BodyCount; ++index) {
        const Body body = _bodies[index];
        if (grown(body) < 1.0F) {
            continue;
        }
        const Vector at = placeOf(body);
        const float far = distance(at, _mine.place);
        if (edible(body)) {
            if (far < _mine.radius + body.radius * 0.4F) {
                _mine.radius = std::sqrt(_mine.radius * _mine.radius + body.radius * body.radius * Food);
                _last        = body;
                _last_place  = at;
                Bytes news = {AteNews, static_cast<std::uint8_t>(_bout), static_cast<std::uint8_t>(index), body.serial};
                put(news, _seconds + BackAfter, TimeUnits);
                // As the other one will read it.
                place(index, static_cast<std::uint8_t>(body.serial + 1U), get(news, 4, TimeUnits));
                _news.push_back(std::move(news));
                events |= Ate;
            }
        } else if (_hurt <= 0.0F && _seconds - body.since > GrowSeconds + Harmless &&
                   far < _mine.radius + body.radius * 0.9F) {
            _last             = body;
            _last_place       = at;
            _mine.radius      = std::max(LeastRadius, _mine.radius * Shrinking);
            _hurt             = HurtSeconds;
            _dash             = 0.0F;
            const float whole = std::max(0.01F, far);
            _mine.speed       = {(_mine.place.x - at.x) / whole * TopSpeed, (_mine.place.y - at.y) / whole * TopSpeed};
            events |= Hit;
        }
    }
    return events;
}

std::uint16_t Rules::decide(bool won, bool eaten)
{
    ++(won ? _points : _their_points);
    _bout_won = won;
    _eaten    = eaten;
    _phase    = Phase::Decided;
    _seconds  = 0.0F;
    if (_host) {
        _news.push_back({PointNews, static_cast<std::uint8_t>(_bout), static_cast<std::uint8_t>(won ? 1 : 0),
                         static_cast<std::uint8_t>(eaten ? 1 : 0)});
    }
    return won ? Won : Lost;
}

std::uint16_t Rules::step(Vector tilt, bool dash, float seconds)
{
    if (_phase == Phase::Over) {
        return 0;
    }
    const float before = _seconds;
    _seconds += seconds;
    if (_phase == Phase::Ready) {
        if (_seconds < ReadySeconds) {
            return 0;
        }
        _phase   = Phase::Playing;
        _seconds = 0.0F;
        return Go;
    }
    if (_phase == Phase::Decided) {
        if (_seconds < DecidedSeconds) {
            return 0;
        }
        if (_points >= PointsToWin || _their_points >= PointsToWin) {
            _phase = Phase::Over;
            return Ended;
        }
        newBout();
        return 0;
    }
    if (_gone) {
        return 0;
    }
    std::uint16_t events = before < CloseFrom && _seconds >= CloseFrom ? Closing : 0;
    _hurt                = std::max(0.0F, _hurt - seconds);
    _dash                = std::max(0.0F, _dash - seconds);
    _dash_wait           = std::max(0.0F, _dash_wait - seconds);
    if (dash && canDash()) {
        const float size = std::hypot(tilt.x, tilt.y);
        const float pace = std::hypot(_mine.speed.x, _mine.speed.y);
        // Where the hand tilts, or where it goes.
        if (size > 0.12F) {
            _dash_to = {tilt.x / size, tilt.y / size};
        } else {
            _dash_to = pace > 1.0F ? Vector{_mine.speed.x / pace, _mine.speed.y / pace} : Vector{0.0F, -1.0F};
        }
        _dash      = DashSeconds;
        _dash_wait = DashEvery;
        _mine.radius *= DashCost;
        _news.push_back({DashNews, static_cast<std::uint8_t>(_bout)});
        events |= Dashed;
    }
    move(tilt, seconds);
    _their.place.x += _their.speed.x * seconds;
    _their.place.y += _their.speed.y * seconds;
    events |= eat();

    // The middle of the small one is well inside the large one.
    if (theyCanEat() && distance(_mine.place, _their.place) < _their.radius - _mine.radius * 0.1F) {
        if (_host) {
            return events | decide(false, true);
        }
        _gone = true;
        _news.push_back({GoneNews, static_cast<std::uint8_t>(_bout)});
        return events;
    }
    if (_host && _seconds >= BoutSeconds) {
        return events | decide(_mine.radius >= _their.radius, false);
    }
    return events;
}

std::optional<Bytes> Rules::takeNews()
{
    if (_news.empty()) {
        return std::nullopt;
    }
    Bytes first = std::move(_news.front());
    _news.erase(_news.begin());
    return first;
}

Bytes Rules::state() const
{
    if (_phase != Phase::Playing) {
        return {};
    }
    Bytes bytes = {static_cast<std::uint8_t>(_bout)};
    put(bytes, _seconds, TimeUnits);
    put(bytes, _mine.place.x, PlaceUnits);
    put(bytes, _mine.place.y, PlaceUnits);
    put(bytes, _mine.speed.x, SpeedUnits);
    put(bytes, _mine.speed.y, SpeedUnits);
    put(bytes, _mine.radius, SizeUnits);
    return bytes;
}

std::uint16_t Rules::receive(const Bytes& news)
{
    if (_phase == Phase::Over || news.size() < 2 || news[1] != static_cast<std::uint8_t>(_bout)) {
        return 0;
    }
    if (news[0] == PointNews && news.size() == 4) {
        return _host || _phase == Phase::Decided ? 0 : decide(news[2] == 0, news[3] != 0);
    }
    std::uint16_t events = 0;
    if (_phase == Phase::Ready) {
        // The other one has already begun.
        _phase   = Phase::Playing;
        _seconds = 0.0F;
        events   = Go;
    }
    if (_phase != Phase::Playing) {
        return 0;
    }
    if (news[0] == AteNews && news.size() == 6 && news[2] < BodyCount) {
        const std::size_t index = news[2];
        // Otherwise both have eaten it: each one keeps what it has seen, and the later clock counts for both.
        const auto serial = static_cast<std::uint8_t>(news[3] + 1U);
        const float since = get(news, 4, TimeUnits);
        const auto& here  = _bodies[index];
        if (here.serial == news[3]) {
            _last_place = placeOf(here);
            place(index, serial, since);
            return events | TheyAte;
        }
        if (here.serial == serial) {
            place(index, serial, std::max(since, here.since));
        }
        return events;
    }
    if (news[0] == DashNews && news.size() == 2) {
        return events | TheyDash;
    }
    if (news[0] == GoneNews && news.size() == 2 && _host) {
        return decide(true, true);
    }
    return events;
}

void Rules::receiveState(const Bytes& state)
{
    if (state.size() != 13 || state[0] != static_cast<std::uint8_t>(_bout) ||
        (_phase != Phase::Playing && _phase != Phase::Ready)) {
        return;
    }
    const float clock = get(state, 1, TimeUnits);
    if (!_host) {
        if (_phase == Phase::Ready) {
            _phase   = Phase::Playing;
            _seconds = clock;
        }
        // The small worlds have to be at the same place on both.
        _seconds += (clock - _seconds) * (std::abs(clock - _seconds) > 0.5F ? 1.0F : 0.1F);
    }
    const Vector place = {get(state, 3, PlaceUnits), get(state, 5, PlaceUnits)};
    _their.speed       = {get(state, 7, SpeedUnits), get(state, 9, SpeedUnits)};
    _their.radius      = std::clamp(get(state, 11, SizeUnits), LeastRadius, LastSpace);
    const float trust  = distance(place, _their.place) > FarAway ? 1.0F : 0.5F;
    _their.place.x += (place.x - _their.place.x) * trust;
    _their.place.y += (place.y - _their.place.y) * trust;
}

}  // namespace tug_of_worlds
