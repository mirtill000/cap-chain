/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion_game/random.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

// A bomb on one device and its manual on the other: who has one does not see the other one. Both are made from the same
// number, another one each time, so that nobody can learn the manual. No dependency on the hardware.
namespace defuse {

inline constexpr int Mistakes      = 3;
inline constexpr int MaximumStages = 6;

enum class Kind : std::uint8_t {
    Wires,
    Symbols,
    Lights,
    Dial,
};
inline constexpr int KindCount = 4;

/* ---------------------------------- Wires --------------------------------- */

enum class Color : std::uint8_t {
    Red,
    Blue,
    Yellow,
    Green,
    White,
};
inline constexpr int WireColors  = 5;
inline constexpr int LightColors = 4;
inline constexpr int WireCount   = 5;

const char* nameOf(Color color);

struct WireRule {
    enum class When : std::uint8_t {
        None,
        TwoOrMore,
        FirstIs,
        LastIs,
        EndsAlike,
        Otherwise,
    };
    enum class Cut : std::uint8_t {
        First,
        Second,
        Third,
        Fourth,
        Last,
        // The first one of the color.
        FirstOf,
    };

    When when   = When::Otherwise;
    Color color = Color::Red;
    Cut cut     = Cut::First;

    std::string condition() const;
    std::string action() const;
};

/* ---------------------------------- Others --------------------------------- */

enum class Symbol : std::uint8_t {
    Star,
    Moon,
    Heart,
    Sun,
    Fish,
    House,
    Drop,
    Bolt,
    Key,
    Tree,
    Cup,
    Umbrella,
};
inline constexpr int SymbolCount = 12;
inline constexpr int RowCount    = 3;
inline constexpr int RowLength   = 6;
inline constexpr int KeyCount    = 4;

// The three buttons of the device.
enum class Button : std::uint8_t {
    Left,
    Ok,
    Right,
};
inline constexpr int LetterCount = 3;
inline constexpr int LampCount   = 3;

struct Manual {
    // The first one that is true counts. The last one always is.
    std::array<WireRule, 4> wires{};
    // The symbols of the bomb are all in one row only: they are pressed in its order.
    std::array<std::array<Symbol, RowLength>, RowCount> rows{};
    std::array<Button, LightColors> lights{};
    // Of a letter and of how many lamps are lit, one or more.
    std::array<std::array<int, LampCount>, LetterCount> dial{};
};

struct Stage {
    Kind kind = Kind::Wires;
    std::array<Color, WireCount> wires{};
    std::array<Symbol, KeyCount> keys{};
    std::vector<Color> flashes;
    int letter = 0;
    int lamps  = 1;
};

// Which wire has to be cut.
int wireToCut(const Manual& manual, const std::array<Color, WireCount>& wires);
// The place of each key in its row of the manual, or -1.
int rowOf(const Manual& manual, const std::array<Symbol, KeyCount>& keys);

enum Event : std::uint8_t {
    // One right step, not the last one.
    Right    = 1U << 0U,
    Solved   = 1U << 1U,
    Wrong    = 1U << 2U,
    Defused  = 1U << 3U,
    Exploded = 1U << 4U,
    Tick     = 1U << 5U,
};

class Bomb {
public:
    // The level goes up with the bombs that were defused.
    void start(std::uint32_t seed, int level);

    // For who has the bomb.
    std::uint8_t step(float seconds);
    std::uint8_t cutWire(int index);
    std::uint8_t pressKey(int index);
    std::uint8_t pressButton(Button button);
    std::uint8_t setDial(int number);

    // For who has the manual: what the other one told.
    void told(int stage, int mistakes, float seconds);
    void end(bool defused);

    const Manual& manual() const
    {
        return _manual;
    }
    const Stage& stage() const
    {
        return _stages[static_cast<std::size_t>(_stage < stages() ? _stage : stages() - 1)];
    }
    int stageNumber() const
    {
        return _stage;
    }
    int stages() const
    {
        return static_cast<int>(_stages.size());
    }
    int mistakes() const
    {
        return _mistakes;
    }
    float secondsLeft() const
    {
        return _seconds;
    }
    bool over() const
    {
        return _over;
    }
    bool defused() const
    {
        return _defused;
    }
    // Keys that are already down, one bit each.
    std::uint8_t keysDown() const
    {
        return _keys_down;
    }
    // Lights that were already answered.
    int answered() const
    {
        return _answered;
    }

private:
    void writeManual();
    Stage makeStage(Kind kind, int level);
    int pick(int count);
    std::uint8_t right(bool last);
    std::uint8_t wrong();

    motion_game::Random _random;
    Manual _manual;
    std::vector<Stage> _stages{Stage{}};
    int _stage              = 0;
    int _mistakes           = 0;
    float _seconds          = 0.0F;
    std::uint8_t _keys_down = 0;
    int _answered           = 0;
    bool _over              = true;
    bool _defused           = false;
};

}  // namespace defuse
