/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cmath>

// The angle between two positions of the device, whatever they are.
namespace view {

struct Direction {
    float x = 0.0F;
    float y = 0.0F;
    float z = 1.0F;
};

inline float lengthOf(const Direction& direction)
{
    return std::sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
}

// From 0 to 180 degrees. Precise also for small angles.
inline float degreesBetween(const Direction& a, const Direction& b)
{
    const Direction cross = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    const float dot       = a.x * b.x + a.y * b.y + a.z * b.z;
    return std::atan2(lengthOf(cross), dot) * 57.29578F;
}

// A turn on the table does not change the force: only the angles from the vertical can be measured.
class AngleMeter {
public:
    void update(const Direction& force)
    {
        if (lengthOf(force) < 0.25F) {
            return;
        }
        if (!_started) {
            _started = true;
            _force   = force;
            _zero    = force;
        }
        constexpr float Part = 0.12F;
        _force.x += (force.x - _force.x) * Part;
        _force.y += (force.y - _force.y) * Part;
        _force.z += (force.z - _force.z) * Part;
    }
    void setZero()
    {
        _zero = _force;
    }
    float degrees() const
    {
        return degreesBetween(_zero, _force);
    }

private:
    bool _started = false;
    Direction _force;
    Direction _zero;
};

}  // namespace view
