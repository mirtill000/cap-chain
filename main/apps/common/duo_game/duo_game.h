/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/link/link_session.h>
#include <apps/common/motion/motion_input.h>
#include <apps/common/motion_game/motion_game.h>
#include <cstdint>
#include <string>
#include <utility>

namespace duo {

using motion_game::StepSeconds;
using motion_game::Theme;

// How a game talks with the same game on the other device.
class Line {
public:
    explicit Line(Session& session) : _session(session)
    {
    }

    // Arrives once and in order.
    void send(Message message)
    {
        message.insert(message.begin(), GameMark);
        _session.send(std::move(message));
    }
    // The last one counts, and it can be lost.
    void state(Message message)
    {
        _session.sendState(std::move(message));
    }

    static constexpr std::uint8_t GameMark = 1;

private:
    Session& _session;
};

struct Round {
    // From 0, for as long as the two are together.
    int number = 0;
    // The same on both.
    std::uint32_t seed = 1;
    // True on one of the two.
    bool host = true;
    Peer partner;
    // The one that begins, or that has the first role: they take turns.
    bool first() const
    {
        return host == (number % 2 == 0);
    }
};

struct Controls {
    motion::MotionInput& motion;
    std::uint32_t now = 0;
    // Pressed since the last step. The first of them happened at this time.
    bool ok                 = false;
    bool previous           = false;
    bool next               = false;
    std::uint32_t pressedAt = 0;
    // OK was released.
    bool okTapped = false;
};

enum class Outcome : std::uint8_t {
    // They play together.
    Together,
    Won,
    Lost,
};

// Rules and drawing of one game for two. DuoGameApp finds the other device and provides all that is around it.
class DuoGame {
public:
    virtual ~DuoGame() = default;

    // Known since the two have met: the instruction can tell the role.
    virtual void prepare(const Round&)
    {
    }
    virtual void start(const Round& round, std::uint32_t now) = 0;
    // Called 60 times for each second of play.
    virtual void step(const Controls& controls, Line& line)  = 0;
    virtual void receive(const Message& message, Line& line) = 0;
    virtual void receiveState(const Message&)
    {
    }
    // The whole screen.
    virtual void draw(lgfx::LGFX_Sprite& canvas) = 0;
    // What was drawn is now on the display.
    virtual void shown(std::uint32_t)
    {
    }
    // Above y 176, on the background color, and the line under it.
    virtual void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) = 0;
    virtual std::string hint() const                                = 0;
    virtual bool over() const                                       = 0;
    virtual Outcome outcome() const                                 = 0;
    // The points, large, and a few words above them.
    virtual std::string result() const = 0;
    virtual std::string summary() const
    {
        return {};
    }
    // The other one went away, or this one is leaving.
    virtual void alone()
    {
    }
};

}  // namespace duo
