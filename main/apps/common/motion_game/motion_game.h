/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/motion/motion_input.h>
#include <cstdint>
#include <string>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace motion_game {

inline constexpr float StepSeconds = 1.0F / 60.0F;

struct Theme {
    std::uint32_t background = 0xFFFFFF;
    std::uint32_t surface    = 0xFFFFFF;
    std::uint32_t text       = 0x000000;
    std::uint32_t secondary  = 0x808080;
    std::uint32_t accent     = 0x808080;
};

struct Controls {
    motion::MotionInput& motion;
    // Pressed since the last step.
    bool ok       = false;
    bool previous = false;
    bool next     = false;
    // OK was released before it became a pause: for the actions that a pause must not cause.
    bool okTapped = false;
    // OK is down now.
    bool okHeld = false;
    // The player wants the nose down when the near side goes down.
    bool invertedPitch = false;

    // For the flying games, from -1 to 1.
    float noseUp() const
    {
        return invertedPitch ? -motion.tiltY() : motion.tiltY();
    }
};

// Rules and drawing of one game. MotionGameApp provides title, instruction, calibration, pause, result and record.
// Memory is taken in the constructor: start(), step() and draw() must not allocate.
class MotionGame {
public:
    virtual ~MotionGame() = default;

    virtual void start() = 0;
    // Called 60 times for each second of play.
    virtual void step(const Controls& controls) = 0;
    // The whole screen.
    virtual void draw(lgfx::LGFX_Sprite& canvas) = 0;
    // The movement to do, above y 176, on the background color.
    virtual void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) = 0;
    virtual bool over() const                                       = 0;
    virtual int score() const                                       = 0;
    virtual std::string scoreText(int score) const
    {
        return std::to_string(score);
    }
    // A few words above the score at the end.
    virtual std::string summary() const
    {
        return "Game over";
    }
    // Nothing happens and nothing can be lost: the display may go off.
    virtual bool resting() const
    {
        return false;
    }
    // More screens beside the title, reached with PREV and NEXT.
    virtual int titlePages() const
    {
        return 0;
    }
    virtual void drawTitlePage(lgfx::LGFX_Sprite&, int)
    {
    }
    // The one that was on the screen when the game was chosen, 0 for the title itself. Before start().
    virtual void choosePage(int)
    {
    }
    // At each turn of the loop, also without a game: for what was read or written in the meantime.
    virtual void idle()
    {
    }
    // The game ended or is being closed: what lasts longer than a game goes to NVS now, if it changed.
    virtual void save()
    {
    }
};

}  // namespace motion_game
