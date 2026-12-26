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

// Parcels for the houses of an island seen from above. Pixels and seconds. No dependency on the display.
namespace mail_plane {

inline constexpr float GameSeconds  = 120.0F;
inline constexpr float FallSeconds  = 1.2F;
inline constexpr float ReloadTime   = 0.7F;
inline constexpr float IslandX      = 120.0F;
inline constexpr float IslandY      = 126.0F;
inline constexpr float IslandRadius = 88.0F;
inline constexpr float RoofRadius   = 13.0F;
inline constexpr float GardenRadius = 24.0F;

enum Event : std::uint8_t {
    NoEvent = 0,
    Dropped = 1 << 0,
    // On the roof, in the garden, or somewhere else.
    OnRoof   = 1 << 1,
    InGarden = 1 << 2,
    Wasted   = 1 << 3,
    // A house waited too long.
    Late     = 1 << 4,
    NewOrder = 1 << 5,
    NewWind  = 1 << 6,
};

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct House {
    Vector place;
    std::uint8_t look = 0;
    // Seconds, 0 for a house that waits for nothing.
    float waiting  = 0.0F;
    float patience = 1.0F;
};

struct Parcel {
    Vector place;
    Vector speed;
    // Seconds until the ground, 0 when it is not there.
    float left = 0.0F;
};

class Rules {
public:
    static constexpr std::size_t HouseCount  = 7;
    static constexpr std::size_t ParcelCount = 3;

    void start(std::uint32_t seed);
    // Turn from -1 to 1, positive to the right. Faster from -1 to 1.
    std::uint8_t step(float turn, float faster, bool drop, float seconds);

    const Vector& plane() const
    {
        return _plane;
    }
    // Degrees clockwise from the top of the screen.
    float heading() const
    {
        return _heading;
    }
    // From -1 to 1, how much it leans.
    float bank() const
    {
        return _bank;
    }
    const std::array<House, HouseCount>& houses() const
    {
        return _houses;
    }
    const std::array<Parcel, ParcelCount>& parcels() const
    {
        return _parcels;
    }
    const Vector& wind() const
    {
        return _wind;
    }
    // Where a parcel dropped now would land.
    Vector landing() const;
    // For the first deliveries that place is shown.
    bool helped() const;
    // Where the last parcel landed.
    const Vector& lastPlace() const
    {
        return _last_place;
    }
    int lastPoints() const
    {
        return _last_points;
    }
    int delivered() const
    {
        return _delivered;
    }
    int row() const
    {
        return _row;
    }
    float secondsLeft() const
    {
        return _seconds_left;
    }
    bool over() const
    {
        return _seconds_left <= 0.0F;
    }
    int score() const
    {
        return _score;
    }

private:
    Vector speed() const;
    void build();
    bool order();
    void changeWind();
    std::uint8_t land(const Vector& place);

    motion_game::Random _random;
    Vector _plane;
    float _heading = 0.0F;
    float _bank    = 0.0F;
    float _pace    = 0.0F;
    std::array<House, HouseCount> _houses{};
    std::array<Parcel, ParcelCount> _parcels{};
    Vector _wind;
    Vector _wind_goal;
    float _until_wind   = 0.0F;
    float _until_order  = 0.0F;
    float _reload       = 0.0F;
    float _seconds_left = 0.0F;
    Vector _last_place;
    int _last_points = 0;
    int _delivered   = 0;
    int _row         = 0;
    int _score       = 0;
};

}  // namespace mail_plane
