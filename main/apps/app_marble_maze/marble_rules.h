/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Mazes that are always new, and a marble that rolls in them. No dependency on the display or on the hardware.
namespace marble {

inline constexpr int MaximumCells = 8;
// Of the field, in pixels.
inline constexpr float FieldSize   = 208.0F;
inline constexpr float HalfWall    = 2.5F;
inline constexpr float StepSeconds = 0.01F;
inline constexpr float FallSeconds = 0.45F;
// A maze of the hard level counts as two.
inline constexpr int HardPoints = 2;

enum class Level : std::uint8_t {
    Normal,
    Hard,
};

// How the walls are made.
enum class Carving : std::uint8_t {
    // Long corridors, few crossings.
    Winding,
    // Many short dead ends.
    Branching,
    // More than one way.
    Looped,
};

enum Event : std::uint8_t {
    NoEvent = 0,
    Hit     = 1U << 0U,
    Solved  = 1U << 1U,
    Fell    = 1U << 2U,
    GotKey  = 1U << 3U,
    Ended   = 1U << 4U,
};

struct Wall {
    float left;
    float top;
    float right;
    float bottom;
};

struct Point {
    float x = 0.0F;
    float y = 0.0F;
};

using Cell = std::pair<int, int>;

class Rules {
public:
    Rules();

    void start(std::uint32_t seed, Level level);
    // The tilt as a part of the gravity, to the right and downwards.
    std::uint8_t step(float tilt_x, float tilt_y);

    Level level() const
    {
        return _level;
    }
    int cells() const
    {
        return _cells;
    }
    float cellSize() const
    {
        return FieldSize / static_cast<float>(_cells);
    }
    const std::vector<Wall>& walls() const
    {
        return _walls;
    }
    // Where the marble falls and begins again.
    const std::vector<Point>& holes() const
    {
        return _holes;
    }
    float holeRadius() const
    {
        return _hole_radius;
    }
    const Point& marble() const
    {
        return _marble;
    }
    const Point& speed() const
    {
        return _speed;
    }
    float radius() const
    {
        return _radius;
    }
    // From 0 to 1 while it goes down.
    float fallen() const
    {
        return _falling / FallSeconds;
    }
    Point goal() const
    {
        return middleOf(_goal);
    }
    // The goal opens with it.
    bool hasKey() const
    {
        return _key_needed;
    }
    bool keyTaken() const
    {
        return !_key_needed || _key_taken;
    }
    Point key() const
    {
        return middleOf(_key);
    }
    // Only what is near the marble is seen.
    bool dark() const
    {
        return _dark;
    }
    // Hundredths of a second.
    int timeLeft() const
    {
        return _time_left;
    }
    bool over() const
    {
        return _time_left <= 0;
    }
    int solved() const
    {
        return _solved;
    }
    int score() const
    {
        return _solved * (_level == Level::Hard ? HardPoints : 1);
    }
    // How strong the last hit was, from 0 to 1.
    float lastHit() const
    {
        return _last_hit;
    }

    // For the tests.
    Carving carving() const
    {
        return _carving;
    }
    std::vector<Cell> wayBetween(const Cell& from, const Cell& to) const;
    Cell startCell() const
    {
        return _start;
    }
    Cell goalCell() const
    {
        return _goal;
    }
    Cell keyCell() const
    {
        return _key;
    }
    bool open(const Cell& from, const Cell& to) const;
    Point middleOf(const Cell& cell) const;

private:
    void build();
    void carve();
    void addLoops();
    void addHoles(const std::vector<Cell>& way);
    void buildWalls();
    void place();
    float collide(const Wall& wall);
    int random(int limit)
    {
        return static_cast<int>(_random.part() * static_cast<float>(limit) * 0.99999F);
    }

    template <typename Value>
    using Grid = std::array<std::array<Value, MaximumCells>, MaximumCells>;

    motion_game::Random _random;
    Level _level     = Level::Normal;
    Carving _carving = Carving::Winding;
    // Walls on the right and below each cell.
    Grid<bool> _right_wall = {};
    Grid<bool> _lower_wall = {};
    std::vector<Wall> _walls;
    std::vector<Point> _holes;
    int _cells = 0;
    Cell _start;
    Cell _goal;
    Cell _key;
    bool _key_needed = false;
    bool _key_taken  = false;
    bool _dark       = false;
    int _solved      = 0;
    int _time_left   = 0;
    Point _marble;
    Point _speed;
    // Where it falls.
    Point _bottom;
    float _radius      = 0.0F;
    float _hole_radius = 0.0F;
    float _falling     = 0.0F;
    float _last_hit    = 0.0F;
};

}  // namespace marble
