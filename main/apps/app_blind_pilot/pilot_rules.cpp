/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pilot_rules.h"

#include <algorithm>
#include <apps/common/motion_game/random.h>
#include <cmath>
#include <utility>

namespace blind_pilot {

namespace {

constexpr float TopSpeed     = 34.0F;
constexpr float Response     = 2.2F;
constexpr float StunSeconds  = 1.4F;
constexpr float Throw        = 55.0F;
constexpr float SwingSeconds = 5.0F;

constexpr int FirstMines = 9;
constexpr int MoreMines  = 2;
constexpr int MostMines  = 17;
// Between two mines there is always room for the submarine, also when both swing.
constexpr float MinesApart  = 41.0F;
constexpr float SwingReach  = 5.0F;
constexpr float FromStart   = 38.0F;
constexpr float FromPort    = 34.0F;
constexpr float FromChest   = 27.0F;
constexpr float ChestsApart = 70.0F;

// The kinds of news.
constexpr std::uint8_t FlareNews    = 1;
constexpr std::uint8_t HappenedNews = 2;

constexpr float PlaceUnits = 100.0F;
constexpr float SpeedUnits = 100.0F;
constexpr float TimeUnits  = 100.0F;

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

void Rules::start(std::uint32_t seed, int level, bool pilot)
{
    *this  = Rules{};
    _pilot = pilot;
    _over  = false;
    motion_game::Random random(seed);
    const auto anywhere = [&random](float radius) {
        // As many in each part of the sea.
        const float angle = random.between(0.0F, 6.2831853F);
        const float away  = std::sqrt(random.part()) * radius;
        return Vector{std::cos(angle) * away, std::sin(angle) * away};
    };
    _place  = {0.0F, SeaRadius - 22.0F};
    _port   = {random.between(-60.0F, 60.0F), 0.0F};
    _port.y = -std::sqrt((SeaRadius - 20.0F) * (SeaRadius - 20.0F) - _port.x * _port.x);

    for (int tries = 0; static_cast<int>(_chests.size()) < Chests; ++tries) {
        const Vector place = anywhere(SeaRadius - 24.0F);
        // After too many tries closer ones are good too.
        const float apart = ChestsApart * std::max(0.4F, 1.0F - static_cast<float>(tries) * 0.002F);
        const bool free   = std::all_of(_chests.begin(), _chests.end(),
                                        [&](const Vector& chest) { return distance(chest, place) > apart; });
        if (free && distance(place, _place) > apart && distance(place, _port) > apart * 0.7F) {
            _chests.push_back(place);
        }
    }
    const int wanted = std::min(MostMines, FirstMines + std::max(0, level) * MoreMines);
    // The swings are chosen for all, so that the same numbers are taken on both.
    for (int tries = 0; tries < 600 && static_cast<int>(_mines.size()) < wanted; ++tries) {
        const Vector place = anywhere(SeaRadius - 12.0F);
        const float angle  = random.between(0.0F, 6.2831853F);
        const float phase  = random.between(0.0F, 6.2831853F);
        const bool swings  = random.part() < 0.3F * static_cast<float>(std::clamp(level, 0, 2));
        const bool free    = std::all_of(_mines.begin(), _mines.end(),
                                         [&](const Mine& mine) { return distance(mine.anchor, place) > MinesApart; });
        const bool useful  = std::all_of(_chests.begin(), _chests.end(),
                                         [&](const Vector& chest) { return distance(chest, place) > FromChest; });
        if (free && useful && distance(place, _place) > FromStart && distance(place, _port) > FromPort) {
            const float reach = swings ? SwingReach : 0.0F;
            _mines.push_back({place, {std::cos(angle) * reach, std::sin(angle) * reach}, phase});
        }
    }
}

Vector Rules::placeOf(const Mine& mine) const
{
    const float part = std::sin((RoundSeconds - _left) * 6.2831853F / SwingSeconds + mine.phase);
    return {mine.anchor.x + mine.swing.x * part, mine.anchor.y + mine.swing.y * part};
}

int Rules::chestsTaken() const
{
    int count = 0;
    for (std::size_t chest = 0; chest < static_cast<std::size_t>(Chests); ++chest) {
        count += taken(chest) ? 1 : 0;
    }
    return count;
}

float Rules::danger() const
{
    float nearest = AlarmReach;
    for (std::size_t index = 0; index < _mines.size(); ++index) {
        if (!exploded(index)) {
            nearest = std::min(nearest, distance(placeOf(_mines[index]), _place) - MineRadius - SubRadius);
        }
    }
    return std::clamp(1.0F - nearest / AlarmReach, 0.0F, 1.0F);
}

std::uint8_t Rules::end(bool arrived, std::uint8_t why)
{
    _over    = true;
    _arrived = arrived;
    return why;
}

std::uint8_t Rules::step(Vector tilt, float seconds)
{
    if (_over) {
        return 0;
    }
    _flare_left = std::max(0.0F, _flare_left - seconds);
    _stunned    = std::max(0.0F, _stunned - seconds);
    _left       = std::max(0.0F, _left - seconds);
    if (!_pilot) {
        // Until the pilot tells it again.
        _place.x += _speed.x * seconds;
        _place.y += _speed.y * seconds;
        return 0;
    }
    const float size = std::hypot(tilt.x, tilt.y);
    if (size > 1.0F) {
        tilt = {tilt.x / size, tilt.y / size};
    }
    const float change = std::min(1.0F, Response * seconds);
    const Vector goal  = stunned() ? Vector{} : Vector{tilt.x * TopSpeed, tilt.y * TopSpeed};
    _speed.x += (goal.x - _speed.x) * change;
    _speed.y += (goal.y - _speed.y) * change;
    _place.x += _speed.x * seconds;
    _place.y += _speed.y * seconds;

    std::uint8_t events = 0;
    const float away    = std::hypot(_place.x, _place.y);
    const bool edge     = away > SeaRadius - SubRadius;
    if (edge) {
        const float kept = (SeaRadius - SubRadius) / away;
        _place           = {_place.x * kept, _place.y * kept};
        // Along the edge it goes on.
        const float out =
            (_speed.x * _place.x + _speed.y * _place.y) / ((SeaRadius - SubRadius) * (SeaRadius - SubRadius));
        if (out > 0.0F) {
            _speed = {_speed.x - _place.x * out, _speed.y - _place.y * out};
        }
        events |= _edge ? 0 : Edge;
    }
    // Told again only after it went away from there.
    _edge = away > SeaRadius - SubRadius - 4.0F && (_edge || edge);

    for (std::size_t index = 0; index < _mines.size() && !stunned(); ++index) {
        const Vector mine = placeOf(_mines[index]);
        const float far   = distance(mine, _place);
        if (exploded(index) || far > MineRadius + SubRadius) {
            continue;
        }
        _gone |= 1U << index;
        --_hull;
        _stunned = StunSeconds;
        _speed   = far < 0.01F ? Vector{0.0F, Throw}
                               : Vector{(_place.x - mine.x) / far * Throw, (_place.y - mine.y) / far * Throw};
        events |= Exploded;
        if (_hull == 0) {
            events |= end(false, Sunk);
            tell(events);
            return events;
        }
    }
    for (std::size_t chest = 0; chest < _chests.size(); ++chest) {
        if (!taken(chest) && distance(_chests[chest], _place) < ChestRadius + SubRadius) {
            _taken |= static_cast<std::uint8_t>(1U << chest);
            events |= Taken;
            events |= open() ? Opened : 0;
        }
    }
    if (open() && distance(_port, _place) < PortRadius) {
        events |= end(true, Arrived);
    } else if (_left <= 0.0F) {
        events |= end(false, TimeUp);
    }
    if (events != 0) {
        tell(events);
    }
    return events;
}

std::uint8_t Rules::flare()
{
    if (_over || _pilot || _flares == 0 || _flare_left > 0.0F) {
        return 0;
    }
    --_flares;
    _flare_left = FlareSeconds;
    _news       = Bytes{FlareNews};
    return Flared;
}

void Rules::tell(std::uint8_t events)
{
    Bytes news = {HappenedNews,
                  events,
                  static_cast<std::uint8_t>(_gone & 0xFFU),
                  static_cast<std::uint8_t>(_gone >> 8U & 0xFFU),
                  static_cast<std::uint8_t>(_gone >> 16U & 0xFFU),
                  _taken,
                  static_cast<std::uint8_t>(_hull)};
    put(news, _left, TimeUnits);
    _news = std::move(news);
}

std::optional<Bytes> Rules::takeNews()
{
    return std::exchange(_news, std::nullopt);
}

Bytes Rules::state() const
{
    if (!_pilot || _over) {
        return {};
    }
    Bytes bytes;
    put(bytes, _place.x, PlaceUnits);
    put(bytes, _place.y, PlaceUnits);
    put(bytes, _speed.x, SpeedUnits);
    put(bytes, _speed.y, SpeedUnits);
    put(bytes, _left, TimeUnits);
    return bytes;
}

std::uint8_t Rules::receive(const Bytes& news)
{
    if (_over || news.empty()) {
        return 0;
    }
    if (_pilot) {
        if (news.size() != 1 || news[0] != FlareNews || _flares == 0) {
            return 0;
        }
        --_flares;
        _flare_left = FlareSeconds;
        return Flared;
    }
    if (news.size() != 9 || news[0] != HappenedNews) {
        return 0;
    }
    const std::uint8_t events = news[1];
    _gone  = news[2] | static_cast<std::uint32_t>(news[3]) << 8U | static_cast<std::uint32_t>(news[4]) << 16U;
    _taken = news[5] & 0x07U;
    _hull  = std::min<int>(news[6], HullPlates);
    _left  = std::clamp(get(news, 7, TimeUnits), 0.0F, RoundSeconds);
    if ((events & Exploded) != 0) {
        _stunned = StunSeconds;
    }
    if ((events & (Arrived | Sunk | TimeUp)) != 0) {
        end((events & Arrived) != 0, 0);
    }
    return events;
}

void Rules::receiveState(const Bytes& state)
{
    if (_pilot || _over || state.size() != 10) {
        return;
    }
    const Vector place = {get(state, 0, PlaceUnits), get(state, 2, PlaceUnits)};
    _speed             = {get(state, 4, SpeedUnits), get(state, 6, SpeedUnits)};
    _left              = std::clamp(get(state, 8, TimeUnits), 0.0F, RoundSeconds);
    // A soft correction, but for a jump.
    const float trust = distance(place, _place) > 20.0F ? 1.0F : 0.4F;
    _place.x += (place.x - _place.x) * trust;
    _place.y += (place.y - _place.y) * trust;
}

}  // namespace blind_pilot
