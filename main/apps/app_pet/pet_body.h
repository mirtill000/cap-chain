/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

namespace pet {

// What the hand does with the device.
struct Hand {
    // From -1 to 1, positive when the right side is lower.
    float tilt = 0.0F;
    // Degrees per second around the axis of the screen.
    float turn = 0.0F;
    // Of the whole acceleration, in g. 1 at rest.
    float force = 1.0F;
};

struct Ball {
    // From the middle of the ground, and above it, in pixels.
    float x      = 0.0F;
    float y      = 0.0F;
    float speed  = 0.0F;
    float rise   = 0.0F;
    float rolled = 0.0F;
};

// Where the pet stands and how it feels the movements of the device, without display and sensor. Pixels from the middle
// of the ground, positive to the right.
class Body {
public:
    static constexpr float Reach      = 66.0F;
    static constexpr float BallReach  = 106.0F;
    static constexpr float BallRadius = 11.0F;
    static constexpr float GameLength = 12.0F;

    // An egg stands still and a sleeping one too: they only lean.
    void step(float seconds, const Hand& hand, bool walks);

    void startGame();
    void stopGame();
    bool playing() const
    {
        return _game_left > 0.0F;
    }

    float x() const
    {
        return _x;
    }
    // In pixels per second.
    float speed() const
    {
        return _speed;
    }
    // From -1 to 1, to the lower side.
    float lean() const
    {
        return _lean;
    }
    // Radians of the steps, while it walks.
    float stride() const
    {
        return _stride;
    }
    // From 1 to 0 after it touched a side or the ball.
    float bump() const
    {
        return _bump;
    }
    bool dizzy() const
    {
        return _dizzy > 0.0F;
    }
    const Ball& ball() const
    {
        return _ball;
    }
    int catches() const
    {
        return _catches;
    }

    // Each of these is told once.
    bool takeCatch();
    bool takeDizzy();
    // From one side to the other and not too fast, like a cradle.
    bool takeSwing();
    // One after the other, without a long pause.
    int swings() const
    {
        return _swings;
    }
    void forgetSwings()
    {
        _swings = 0;
    }

private:
    void feel(float seconds, const Hand& hand);
    void stand(float seconds, float tilt);
    void chase(float seconds, float tilt);
    void hold();

    float _x           = 0.0F;
    float _speed       = 0.0F;
    float _lean        = 0.0F;
    float _stride      = 0.0F;
    float _bump        = 0.0F;
    float _still       = 0.0F;
    float _dizzy       = 0.0F;
    float _whirl       = 0.0F;
    float _game_left   = 0.0F;
    float _catch_pause = 0.0F;
    Ball _ball;
    int _catches      = 0;
    int _side         = 0;
    int _swings       = 0;
    float _side_since = 0.0F;
    bool _new_catch   = false;
    bool _new_dizzy   = false;
    bool _new_swing   = false;
};

}  // namespace pet
