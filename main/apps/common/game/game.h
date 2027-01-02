/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <cstdint>
#include <string>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace game {

inline constexpr std::uint32_t StepMs = 10;
inline constexpr float StepSeconds    = static_cast<float>(StepMs) / 1000.0F;

struct Theme {
    std::uint32_t background = 0xFFFFFF;
    std::uint32_t surface    = 0xFFFFFF;
    std::uint32_t text       = 0x000000;
    std::uint32_t secondary  = 0x808080;
    std::uint32_t accent     = 0x808080;
};

// Rules and drawing of one game. GameApp provides time, pause, results and records.
class Game {
public:
    virtual ~Game() = default;

    virtual void start() = 0;
    // True when the game uses the event. An unused OK pauses.
    virtual bool input(input::KeyEvent event) = 0;
    // Called every StepMs of play.
    virtual void step() = 0;
    // The progress goes from 0 to 1 between two steps.
    virtual void draw(lgfx::LGFX_Sprite& canvas, float progress) = 0;
    // Called once a frame has reached the display.
    virtual void presented()
    {
    }
    // False while the picture does not change, to read the buttons without delay.
    virtual bool animating() const
    {
        return true;
    }
    virtual bool over() const = 0;
    virtual int score() const = 0;
    virtual std::string scoreText(int score) const
    {
        return std::to_string(score);
    }
    // What is needed to go on later with a game left halfway. Empty when it always starts again.
    virtual std::string save() const
    {
        return {};
    }
    // False, with nothing changed, when the text is not a game to go on with.
    virtual bool load(const std::string& saved)
    {
        (void)saved;
        return false;
    }
    // Something to choose with PREV and NEXT before playing, such as how hard it is. Empty when there is nothing.
    virtual std::string choice() const
    {
        return {};
    }
    virtual void choose(int direction)
    {
        (void)direction;
    }
    // Right side of the header, the record when empty.
    virtual std::string status() const
    {
        return {};
    }
};

// Equally likely values from 0 to limit - 1.
std::uint32_t random(std::uint32_t limit);

}  // namespace game
