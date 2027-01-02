/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "marble_rules.h"

#include <algorithm>
#include <cmath>

namespace marble {

namespace {

constexpr int FirstCells      = 4;
constexpr int FirstHardCells  = 5;
constexpr int LastHardCells   = 7;
constexpr int StartTime       = 4500;
constexpr int TimePerMaze     = 1200;
constexpr int TimePerHardMaze = 1800;
constexpr int TimeForKey      = 600;
constexpr int MaximumTime     = 9900;
constexpr float Gravity       = 1000.0F;
constexpr float Friction      = 1.1F;
constexpr float Bounce        = 0.32F;
constexpr float MaximumPace   = 260.0F;
constexpr float HitPace       = 70.0F;
// Mazes solved before something new is met.
constexpr int NewCornersFrom = 2;
constexpr int NewKindsFrom   = 3;
constexpr int HolesFrom      = 5;
constexpr int KeyFrom        = 7;
constexpr int HardKeyFrom    = 1;
constexpr int HardDarkFrom   = 2;

constexpr std::array<Cell, 4> Ways = {{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};

}  // namespace

Rules::Rules()
{
    constexpr std::size_t Cells = MaximumCells * MaximumCells;
    _walls.reserve(2 * Cells);
    _holes.reserve(Cells);
}

void Rules::start(std::uint32_t seed, Level level)
{
    _random    = motion_game::Random(seed);
    _level     = level;
    _solved    = 0;
    _time_left = StartTime;
    build();
}

Point Rules::middleOf(const Cell& cell) const
{
    return {(static_cast<float>(cell.first) + 0.5F) * cellSize(),
            (static_cast<float>(cell.second) + 0.5F) * cellSize()};
}

bool Rules::open(const Cell& from, const Cell& to) const
{
    const auto& [x1, y1] = from;
    const auto& [x2, y2] = to;
    if (x2 < 0 || y2 < 0 || x2 >= _cells || y2 >= _cells) {
        return false;
    }
    return x1 != x2 ? !_right_wall[y1][std::min(x1, x2)] : !_lower_wall[std::min(y1, y2)][x1];
}

// The shortest one, with both ends.
std::vector<Cell> Rules::wayBetween(const Cell& from, const Cell& to) const
{
    Grid<Cell> before = {};
    Grid<bool> seen   = {};
    std::vector<Cell> queue{to};
    seen[to.second][to.first] = true;
    for (std::size_t index = 0; index < queue.size() && !seen[from.second][from.first]; ++index) {
        const Cell cell = queue[index];
        for (const auto& way : Ways) {
            const Cell next = {cell.first + way.first, cell.second + way.second};
            if (open(cell, next) && !seen[next.second][next.first]) {
                seen[next.second][next.first]   = true;
                before[next.second][next.first] = cell;
                queue.push_back(next);
            }
        }
    }
    std::vector<Cell> result{from};
    while (result.back() != to) {
        const Cell cell = result.back();
        result.push_back(before[cell.second][cell.first]);
    }
    return result;
}

void Rules::carve()
{
    for (auto& row : _right_wall) {
        row.fill(true);
    }
    for (auto& row : _lower_wall) {
        row.fill(true);
    }
    // Every cell can be reached in exactly one way. Going on from the last cell makes long corridors, from any of them
    // many short ones.
    Grid<bool> visited = {};
    std::vector<Cell> path{{random(_cells), random(_cells)}};
    visited[path[0].second][path[0].first] = true;
    while (!path.empty()) {
        const int last    = static_cast<int>(path.size()) - 1;
        const int chosen  = _carving == Carving::Branching && random(4) != 0 ? random(last + 1) : last;
        const auto [x, y] = path[static_cast<std::size_t>(chosen)];
        std::array<Cell, 4> choices;
        int count = 0;
        for (const auto& way : Ways) {
            const Cell next = {x + way.first, y + way.second};
            if (next.first >= 0 && next.first < _cells && next.second >= 0 && next.second < _cells &&
                !visited[next.second][next.first]) {
                choices[static_cast<std::size_t>(count++)] = next;
            }
        }
        if (count == 0) {
            path.erase(path.begin() + chosen);
            continue;
        }
        const Cell next = choices[static_cast<std::size_t>(random(count))];
        if (next.first != x) {
            _right_wall[y][std::min(x, next.first)] = false;
        } else {
            _lower_wall[std::min(y, next.second)][x] = false;
        }
        visited[next.second][next.first] = true;
        path.push_back(next);
    }
}

void Rules::addLoops()
{
    for (int count = 0; count < _cells; ++count) {
        const int across = random(_cells - 1);
        const int along  = random(_cells);
        if (random(2) == 0) {
            _right_wall[along][across] = false;
        } else {
            _lower_wall[across][along] = false;
        }
    }
}

void Rules::addHoles(const std::vector<Cell>& way)
{
    const auto on_way = [&way](const Cell& cell) { return std::find(way.begin(), way.end(), cell) != way.end(); };
    // At the end of the wrong corridors, that nobody has to enter.
    const int most = _level == Level::Hard ? 2 + _solved / 2 : 1 + (_solved - HolesFrom) / 2;
    std::vector<Cell> ends;
    for (int y = 0; y < _cells; ++y) {
        for (int x = 0; x < _cells; ++x) {
            const Cell cell  = {x, y};
            const auto exits = std::count_if(Ways.begin(), Ways.end(),
                                             [&](const Cell& to) { return open(cell, {x + to.first, y + to.second}); });
            if (exits == 1 && !on_way(cell)) {
                ends.push_back(cell);
            }
        }
    }
    for (int count = 0; count < most && !ends.empty(); ++count) {
        const auto index = static_cast<std::size_t>(random(static_cast<int>(ends.size())));
        _holes.push_back(middleOf(ends[index]));
        ends.erase(ends.begin() + static_cast<std::ptrdiff_t>(index));
    }
    if (_level != Level::Hard) {
        return;
    }
    // On the way too, along one wall of a straight piece: there is room on the other side.
    const float aside = cellSize() / 2.0F - HalfWall - _hole_radius;
    int wanted        = 1 + _solved / 2;
    for (std::size_t index = 2; index + 2 < way.size() && wanted > 0; ++index) {
        const Cell& from = way[index - 1];
        const Cell& to   = way[index + 1];
        const bool flat  = from.second == to.second;
        if ((!flat && from.first != to.first) || random(3) != 0) {
            continue;
        }
        Point hole       = middleOf(way[index]);
        const float side = random(2) == 0 ? -aside : aside;
        (flat ? hole.y : hole.x) += side;
        _holes.push_back(hole);
        --wanted;
        // Never two of them in a row.
        index += 2;
    }
}

void Rules::buildWalls()
{
    const float cell = cellSize();
    _walls.clear();
    const auto add = [this](float x1, float y1, float x2, float y2) {
        _walls.push_back({x1 - HalfWall, y1 - HalfWall, x2 + HalfWall, y2 + HalfWall});
    };
    add(0, 0, FieldSize, 0);
    add(0, FieldSize, FieldSize, FieldSize);
    add(0, 0, 0, FieldSize);
    add(FieldSize, 0, FieldSize, FieldSize);
    for (int y = 0; y < _cells; ++y) {
        for (int x = 0; x < _cells; ++x) {
            const float left = static_cast<float>(x) * cell;
            const float top  = static_cast<float>(y) * cell;
            if (x + 1 < _cells && _right_wall[y][x]) {
                add(left + cell, top, left + cell, top + cell);
            }
            if (y + 1 < _cells && _lower_wall[y][x]) {
                add(left, top + cell, left + cell, top + cell);
            }
        }
    }
}

void Rules::build()
{
    const bool hard = _level == Level::Hard;
    _cells =
        hard ? std::min(LastHardCells, FirstHardCells + _solved / 2) : std::min(MaximumCells, FirstCells + _solved);
    _carving = hard || _solved >= NewKindsFrom ? static_cast<Carving>(random(3)) : Carving::Winding;
    carve();
    if (_carving == Carving::Looped) {
        addLoops();
    }
    const int last = _cells - 1;
    _start         = {0, 0};
    _goal          = {last, last};
    if (hard || _solved >= NewCornersFrom) {
        // From any corner to the corner that is the farthest along the way.
        const std::array<Cell, 4> corners = {{{0, 0}, {last, 0}, {0, last}, {last, last}}};
        _start                            = corners[static_cast<std::size_t>(random(4))];
        std::size_t farthest              = 0;
        for (const auto& corner : corners) {
            if (const auto length = wayBetween(_start, corner).size(); length > farthest) {
                farthest = length;
                _goal    = corner;
            }
        }
    }
    _radius      = std::min(10.0F, cellSize() * (hard ? 0.2F : 0.27F));
    _hole_radius = hard ? _radius * 0.8F : _radius;

    auto way    = wayBetween(_start, _goal);
    _key_needed = _solved >= (hard ? HardKeyFrom : KeyFrom) && random(2) == 0;
    _key_taken  = false;
    if (_key_needed) {
        // Where the detour is the longest, among some.
        std::size_t longest = 0;
        for (int count = 0; count < 6; ++count) {
            const Cell cell = {random(_cells), random(_cells)};
            if (cell == _start || cell == _goal) {
                continue;
            }
            const auto there = wayBetween(_start, cell);
            const auto back  = wayBetween(cell, _goal);
            if (there.size() + back.size() > longest) {
                longest = there.size() + back.size();
                _key    = cell;
                way     = there;
                way.insert(way.end(), back.begin() + 1, back.end());
            }
        }
        _key_needed = longest > 0;
    }
    _dark = hard && _solved >= HardDarkFrom && random(3) == 0;
    _holes.clear();
    if (hard || _solved >= HolesFrom) {
        addHoles(way);
    }
    buildWalls();
    place();
}

void Rules::place()
{
    _marble  = middleOf(_start);
    _speed   = {};
    _falling = 0.0F;
}

// Returns how strong it was.
float Rules::collide(const Wall& wall)
{
    const float near_x   = std::clamp(_marble.x, wall.left, wall.right);
    const float near_y   = std::clamp(_marble.y, wall.top, wall.bottom);
    const float away_x   = _marble.x - near_x;
    const float away_y   = _marble.y - near_y;
    const float distance = std::hypot(away_x, away_y);
    // A step is shorter than the radius: the center never gets inside a wall.
    if (distance >= _radius || distance < 0.0001F) {
        return 0.0F;
    }
    const float normal_x = away_x / distance;
    const float normal_y = away_y / distance;
    _marble              = {near_x + normal_x * _radius, near_y + normal_y * _radius};
    const float impact   = _speed.x * normal_x + _speed.y * normal_y;
    if (impact >= 0.0F) {
        return 0.0F;
    }
    _speed.x -= (1.0F + Bounce) * impact * normal_x;
    _speed.y -= (1.0F + Bounce) * impact * normal_y;
    return -impact;
}

std::uint8_t Rules::step(float tilt_x, float tilt_y)
{
    if (over()) {
        return NoEvent;
    }
    std::uint8_t events = --_time_left <= 0 ? Ended : NoEvent;
    if (_falling > 0.0F) {
        _falling += StepSeconds;
        _marble.x += (_bottom.x - _marble.x) * 0.2F;
        _marble.y += (_bottom.y - _marble.y) * 0.2F;
        if (_falling >= FallSeconds) {
            place();
        }
        return events;
    }

    const float drag = 1.0F - Friction * StepSeconds;
    _speed.x         = (_speed.x + tilt_x * Gravity * StepSeconds) * drag;
    _speed.y         = (_speed.y + tilt_y * Gravity * StepSeconds) * drag;
    const float pace = std::hypot(_speed.x, _speed.y);
    if (pace > MaximumPace) {
        _speed.x *= MaximumPace / pace;
        _speed.y *= MaximumPace / pace;
    }
    _marble.x += _speed.x * StepSeconds;
    _marble.y += _speed.y * StepSeconds;
    float strongest = 0.0F;
    for (const auto& wall : _walls) {
        strongest = std::max(strongest, collide(wall));
    }
    if (strongest > HitPace) {
        _last_hit = std::min(1.0F, strongest / MaximumPace);
        events |= Hit;
    }

    const auto near = [this](const Point& place, float distance) {
        return std::hypot(_marble.x - place.x, _marble.y - place.y) < distance;
    };
    for (const auto& hole : _holes) {
        if (near(hole, _hole_radius)) {
            _bottom  = hole;
            _falling = StepSeconds;
            _speed   = {};
            return events | Fell;
        }
    }
    if (_key_needed && !_key_taken && near(key(), _radius * 1.6F)) {
        _key_taken = true;
        events |= GotKey;
    }
    if (keyTaken() && near(goal(), _radius)) {
        ++_solved;
        _time_left = std::max(1, _time_left) + (_level == Level::Hard ? TimePerHardMaze : TimePerMaze);
        build();
        _time_left = std::min(MaximumTime, _time_left + (_key_needed ? TimeForKey : 0));
        events     = static_cast<std::uint8_t>((events & ~Ended) | Solved);
    }
    return events;
}

}  // namespace marble
