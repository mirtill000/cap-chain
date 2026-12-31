/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

// Two marbles on a round table that shrinks: who falls gives a point to the other one. Both devices move everything, so
// that the own marble answers at once, but only the host decides who falls; the guest corrects itself on what the host
// tells. Places are from the center, x to the right and y down as this player sees them: the other one sees them turned
// by 180 degrees. No dependency on the hardware.
namespace sumo {

inline constexpr float FirstTable       = 92.0F;
inline constexpr float LastTable        = 12.0F;
inline constexpr float MarbleRadius     = 14.0F;
inline constexpr float DashEverySeconds = 2.5F;
inline constexpr int PointsToWin        = 3;

struct Vector {
    float x = 0.0F;
    float y = 0.0F;
};

struct Marble {
    Vector place;
    Vector speed;
};

enum class Phase : std::uint8_t {
    // Still, before "Go!".
    Ready,
    Fighting,
    // Somebody fell.
    Fallen,
    Over,
};

enum Event : std::uint8_t {
    Go       = 1U << 0U,
    Bump     = 1U << 1U,
    Fell     = 1U << 2U,
    Won      = 1U << 3U,
    Dashed   = 1U << 4U,
    TheyDash = 1U << 5U,
    Ended    = 1U << 6U,
};

using Bytes = std::vector<std::uint8_t>;

class Rules {
public:
    void start(bool host);
    // The tilt goes from -1 to 1. The dash goes where the hand pushes, or to the other marble.
    std::uint8_t step(Vector push, bool dash, float seconds);

    // For the other device. What must arrive, once and in order.
    std::optional<Bytes> takeNews();
    // The last one counts: the host tells the places, the guest its push.
    Bytes state() const;
    // Milliseconds, there and back.
    int roundTrip() const;
    std::uint8_t receive(const Bytes& news);
    void receiveState(const Bytes& state);

    Phase phase() const
    {
        return _phase;
    }
    const Marble& mine() const
    {
        return _marbles[0];
    }
    const Marble& their() const
    {
        return _marbles[1];
    }
    float table() const;
    // From 0 to 1, ready.
    float dashCharge() const;
    // Seconds in this phase.
    float seconds() const
    {
        return _seconds;
    }
    float bump() const
    {
        return _bump;
    }
    bool iFell() const
    {
        return _i_fell;
    }
    int points() const
    {
        return _points;
    }
    int theirPoints() const
    {
        return _their_points;
    }
    bool won() const
    {
        return _points >= PointsToWin;
    }

private:
    void newBout();
    std::uint8_t fall(bool mine);
    void launch(std::size_t index, Vector push);
    std::uint8_t move(float seconds);
    // The own push of the host waits as long as that of the guest travels: otherwise it would win more.
    Vector delayed(Vector push);

    // This player first.
    std::array<Marble, 2> _marbles{};
    std::array<Vector, 2> _push{};
    std::array<float, 2> _dash_wait{};
    static constexpr std::size_t LongestWait = 8;
    std::array<Vector, LongestWait> _pushes{};
    // Steps, from a state of the host to the answer of the guest.
    float _round_trip   = 0.0F;
    std::uint8_t _steps = 0;
    std::uint8_t _heard = 0;
    std::optional<Bytes> _news;
    Phase _phase      = Phase::Over;
    bool _host        = true;
    bool _i_fell      = false;
    float _seconds    = 0.0F;
    float _bump       = 0.0F;
    int _bout         = 0;
    int _points       = 0;
    int _their_points = 0;
};

}  // namespace sumo
