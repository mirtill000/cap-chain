/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "defuse_rules.h"

#include <algorithm>
#include <cmath>

namespace defuse {

namespace {

constexpr float FirstSeconds    = 150.0F;
constexpr float SecondsPerStage = 20.0F;
constexpr float WrongSeconds    = 10.0F;
constexpr int FirstStages       = 3;

std::string lower(const char* text)
{
    std::string word = text;
    word[0]          = static_cast<char>(word[0] - 'A' + 'a');
    return word;
}

int countOf(const std::array<Color, WireCount>& wires, Color color)
{
    return static_cast<int>(std::count(wires.begin(), wires.end(), color));
}

bool applies(const WireRule& rule, const std::array<Color, WireCount>& wires)
{
    switch (rule.when) {
        case WireRule::When::None:
            return countOf(wires, rule.color) == 0;
        case WireRule::When::TwoOrMore:
            return countOf(wires, rule.color) >= 2;
        case WireRule::When::FirstIs:
            return wires.front() == rule.color;
        case WireRule::When::LastIs:
            return wires.back() == rule.color;
        case WireRule::When::EndsAlike:
            return wires.front() == wires.back();
        default:
            return true;
    }
}

}  // namespace

const char* nameOf(Color color)
{
    constexpr std::array<const char*, WireColors> Names = {"Red", "Blue", "Yellow", "Green", "White"};
    return Names[static_cast<std::size_t>(color)];
}

std::string WireRule::condition() const
{
    const auto name = lower(nameOf(color));
    switch (when) {
        case When::None:
            return "No " + name + " wire?";
        case When::TwoOrMore:
            return "Two or more " + name + "?";
        case When::FirstIs:
            return "The first is " + name + "?";
        case When::LastIs:
            return "The last is " + name + "?";
        case When::EndsAlike:
            return "First and last alike?";
        default:
            return "None of these?";
    }
}

std::string WireRule::action() const
{
    switch (cut) {
        case Cut::First:
            return "Cut the first";
        case Cut::Second:
            return "Cut the second";
        case Cut::Third:
            return "Cut the third";
        case Cut::Fourth:
            return "Cut the fourth";
        case Cut::Last:
            return "Cut the last";
        default:
            return "Cut the first " + lower(nameOf(color));
    }
}

int wireToCut(const Manual& manual, const std::array<Color, WireCount>& wires)
{
    for (const auto& rule : manual.wires) {
        if (!applies(rule, wires)) {
            continue;
        }
        if (rule.cut == WireRule::Cut::FirstOf) {
            return static_cast<int>(std::find(wires.begin(), wires.end(), rule.color) - wires.begin());
        }
        return static_cast<int>(rule.cut);
    }
    return 0;
}

int rowOf(const Manual& manual, const std::array<Symbol, KeyCount>& keys)
{
    int found = -1;
    for (int row = 0; row < RowCount; ++row) {
        const auto& line = manual.rows[static_cast<std::size_t>(row)];
        if (std::all_of(keys.begin(), keys.end(),
                        [&line](Symbol key) { return std::find(line.begin(), line.end(), key) != line.end(); })) {
            if (found >= 0) {
                return -1;
            }
            found = row;
        }
    }
    return found;
}

int Bomb::pick(int count)
{
    return std::min(count - 1, static_cast<int>(_random.part() * static_cast<float>(count)));
}

void Bomb::writeManual()
{
    using When = WireRule::When;
    using Cut  = WireRule::Cut;
    // Three questions of different kinds, then the last rule.
    std::array<When, 5> kinds = {When::None, When::TwoOrMore, When::FirstIs, When::LastIs, When::EndsAlike};
    for (std::size_t index = kinds.size() - 1; index > 0; --index) {
        std::swap(kinds[index], kinds[static_cast<std::size_t>(pick(static_cast<int>(index) + 1))]);
    }
    int last_cut = -1;
    for (std::size_t index = 0; index < _manual.wires.size(); ++index) {
        auto& rule = _manual.wires[index];
        rule.when  = index < 3 ? kinds[index] : When::Otherwise;
        rule.color = static_cast<Color>(pick(WireColors));
        int cut    = 0;
        do {
            cut = pick(5);
        } while (cut == last_cut);
        last_cut = cut;
        rule.cut = static_cast<Cut>(cut);
        if (rule.when == When::TwoOrMore && pick(2) == 0) {
            rule.cut = Cut::FirstOf;
        }
    }

    for (auto& row : _manual.rows) {
        std::array<Symbol, SymbolCount> all{};
        for (std::size_t index = 0; index < all.size(); ++index) {
            all[index] = static_cast<Symbol>(index);
        }
        for (std::size_t index = all.size() - 1; index > 0; --index) {
            std::swap(all[index], all[static_cast<std::size_t>(pick(static_cast<int>(index) + 1))]);
        }
        std::copy_n(all.begin(), row.size(), row.begin());
    }

    // Each button has a color, one of them two.
    std::array<int, LightColors> buttons = {0, 1, 2, pick(3)};
    for (std::size_t index = buttons.size() - 1; index > 0; --index) {
        std::swap(buttons[index], buttons[static_cast<std::size_t>(pick(static_cast<int>(index) + 1))]);
    }
    for (std::size_t index = 0; index < buttons.size(); ++index) {
        _manual.lights[index] = static_cast<Button>(buttons[index]);
    }

    for (auto& line : _manual.dial) {
        for (auto& number : line) {
            number = pick(10);
        }
    }
}

Stage Bomb::makeStage(Kind kind, int level)
{
    Stage stage;
    stage.kind = kind;
    switch (kind) {
        case Kind::Wires:
            for (auto& wire : stage.wires) {
                wire = static_cast<Color>(pick(WireColors));
            }
            break;
        case Kind::Symbols:
            do {
                auto row = _manual.rows[static_cast<std::size_t>(pick(RowCount))];
                for (std::size_t index = row.size() - 1; index > 0; --index) {
                    std::swap(row[index], row[static_cast<std::size_t>(pick(static_cast<int>(index) + 1))]);
                }
                std::copy_n(row.begin(), stage.keys.size(), stage.keys.begin());
            } while (rowOf(_manual, stage.keys) < 0);
            break;
        case Kind::Lights:
            for (int count = 0; count < std::min(6, 3 + level / 2); ++count) {
                stage.flashes.push_back(static_cast<Color>(pick(LightColors)));
            }
            break;
        case Kind::Dial:
            stage.letter = pick(LetterCount);
            stage.lamps  = 1 + pick(LampCount);
            break;
    }
    return stage;
}

void Bomb::start(std::uint32_t seed, int level)
{
    *this   = Bomb{};
    _random = motion_game::Random(seed);
    // The first numbers of near seeds are alike.
    for (int count = 0; count < 8; ++count) {
        _random.part();
    }
    // Three equal rows have no answer: written again.
    do {
        writeManual();
    } while ([this]() {
        for (int one = 0; one < RowCount; ++one) {
            for (int other = one + 1; other < RowCount; ++other) {
                const auto& row  = _manual.rows[static_cast<std::size_t>(one)];
                const auto& near = _manual.rows[static_cast<std::size_t>(other)];
                if (std::count_if(row.begin(), row.end(), [&near](Symbol symbol) {
                        return std::find(near.begin(), near.end(), symbol) != near.end();
                    }) > 4) {
                    return true;
                }
            }
        }
        return false;
    }());

    const int count = std::min(MaximumStages, FirstStages + std::max(0, level));
    _stages.clear();
    int before = -1;
    for (int index = 0; index < count; ++index) {
        int kind = 0;
        // The first ones are all different.
        do {
            kind = pick(KindCount);
        } while (kind == before ||
                 (index < KindCount && std::any_of(_stages.begin(), _stages.end(), [kind](const Stage& stage) {
                      return stage.kind == static_cast<Kind>(kind);
                  })));
        before = kind;
        _stages.push_back(makeStage(static_cast<Kind>(kind), std::max(0, level)));
    }
    _seconds = FirstSeconds + SecondsPerStage * static_cast<float>(count - FirstStages);
    _over    = false;
}

std::uint8_t Bomb::step(float seconds)
{
    if (_over) {
        return 0;
    }
    const float before = std::ceil(_seconds);
    _seconds           = std::max(0.0F, _seconds - seconds);
    if (_seconds <= 0.0F) {
        end(false);
        return Exploded;
    }
    return std::ceil(_seconds) != before ? Tick : 0;
}

std::uint8_t Bomb::right(bool last)
{
    if (!last) {
        return Right;
    }
    _keys_down = 0;
    _answered  = 0;
    if (++_stage < stages()) {
        return Solved;
    }
    end(true);
    return Solved | Defused;
}

std::uint8_t Bomb::wrong()
{
    _answered = 0;
    _seconds  = std::max(0.0F, _seconds - WrongSeconds);
    if (++_mistakes >= Mistakes || _seconds <= 0.0F) {
        end(false);
        return Wrong | Exploded;
    }
    return Wrong;
}

std::uint8_t Bomb::cutWire(int index)
{
    if (_over || stage().kind != Kind::Wires) {
        return 0;
    }
    return index == wireToCut(_manual, stage().wires) ? right(true) : wrong();
}

std::uint8_t Bomb::pressKey(int index)
{
    if (_over || stage().kind != Kind::Symbols || index < 0 || index >= KeyCount ||
        (_keys_down & (1U << static_cast<unsigned>(index))) != 0) {
        return 0;
    }
    const auto& keys = stage().keys;
    const auto& row  = _manual.rows[static_cast<std::size_t>(rowOf(_manual, keys))];
    // The first one of the row that is still up.
    for (const auto symbol : row) {
        const auto place = std::find(keys.begin(), keys.end(), symbol) - keys.begin();
        if (place == KeyCount || (_keys_down & (1U << static_cast<unsigned>(place))) != 0) {
            continue;
        }
        if (place != index) {
            return wrong();
        }
        _keys_down |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(index));
        return right(_keys_down == (1U << static_cast<unsigned>(KeyCount)) - 1U);
    }
    return 0;
}

std::uint8_t Bomb::pressButton(Button button)
{
    if (_over || stage().kind != Kind::Lights) {
        return 0;
    }
    const auto& flashes = stage().flashes;
    const auto color    = flashes[static_cast<std::size_t>(_answered)];
    if (_manual.lights[static_cast<std::size_t>(color)] != button) {
        return wrong();
    }
    ++_answered;
    return right(_answered == static_cast<int>(flashes.size()));
}

std::uint8_t Bomb::setDial(int number)
{
    if (_over || stage().kind != Kind::Dial) {
        return 0;
    }
    const auto& line = _manual.dial[static_cast<std::size_t>(stage().letter)];
    return number == line[static_cast<std::size_t>(stage().lamps - 1)] ? right(true) : wrong();
}

void Bomb::told(int stage, int mistakes, float seconds)
{
    if (_over) {
        return;
    }
    _stage    = std::clamp(stage, 0, stages());
    _mistakes = std::clamp(mistakes, 0, Mistakes);
    _seconds  = seconds;
}

void Bomb::end(bool defused)
{
    _over    = true;
    _defused = defused;
}

}  // namespace defuse
