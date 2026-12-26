/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstddef>
#include <cstdint>

// Grains of sand on a grid. No dependency on the display or on the hardware.
namespace sand_art {

inline constexpr int GridSize   = 120;
inline constexpr int ColorCount = 8;
// Each color has some shades, so that the grains can be told apart.
inline constexpr int ShadeCount = 4;
// Less gravity than this along the picture does not move the sand.
inline constexpr float LeastGravity = 0.13F;

enum Event : std::uint8_t {
    NoEvent = 0,
    // There is no more room where the sand comes from.
    Blocked = 1 << 0,
    Emptied = 1 << 1,
};

class Rules {
public:
    void start(std::uint32_t seed);
    // Gravity along the picture, from -1 to 1: x to the right, y down.
    void setGravity(float x, float y);
    void chooseColor(int direction);
    int color() const
    {
        return _color;
    }
    void pour(bool on);
    bool pouring() const
    {
        return _pouring;
    }
    // Throws all the sand away, in a moment.
    void shake();
    bool shaking() const
    {
        return _shaking > 0;
    }
    // 60 for each second.
    std::uint8_t step();

    // The device lies too flat for the sand to fall.
    bool flat() const
    {
        return _flat;
    }
    // Nothing moves.
    bool still() const
    {
        return !_pouring && _shaking == 0 && (_flat || _quiet >= QuietPasses);
    }
    int grains() const
    {
        return _grains;
    }
    // Where the sand comes from: on the border, on the higher side.
    float spoutX() const
    {
        return _spout_x;
    }
    float spoutY() const
    {
        return _spout_y;
    }
    // 0 is empty, then 1 + color * ShadeCount + shade.
    const std::uint8_t* row(int y) const
    {
        return &_cells[static_cast<std::size_t>((y + 1) * Stride + 1)];
    }

private:
    // A border around the grid is never free: no other check is needed at the sides.
    static constexpr int Stride      = GridSize + 2;
    static constexpr int QuietPasses = 12;

    std::uint32_t random();
    void moveSpout();
    bool pourGrains();
    void throwSome();
    // True when some grain moved.
    bool fall();

    std::array<std::uint8_t, static_cast<std::size_t>(Stride) * Stride> _cells{};
    std::uint32_t _random = 1;
    // Direction of gravity in turns of 45 degrees, clockwise from the right.
    float _direction = 2.0F;
    float _strength  = 0.0F;
    float _passes    = 0.0F;
    float _spout_x   = GridSize / 2.0F;
    float _spout_y   = 0.0F;
    int _color       = 0;
    int _grains      = 0;
    int _shaking     = 0;
    // Steps without a new grain, and falls without a movement.
    int _blocked  = 0;
    int _quiet    = 0;
    bool _pouring = false;
    bool _flat    = true;
};

}  // namespace sand_art
