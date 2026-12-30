/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "safe_rules.h"

#include <apps/common/motion_game/motion_game.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <memory>
#include <string>

namespace safe_cracker {

inline constexpr motion_game::Theme Theme = {
    .background = 0xD0EBE6,
    .surface    = 0xF7FDFC,
    .text       = 0x22524D,
    .secondary  = 0x5E918B,
    .accent     = 0x45A79C,
};

// The dial is still on the screen and turns with the device. The mark, the lamps and the words stay upright.
class SafeCrackerGame : public motion_game::MotionGame {
public:
    // Without hints nothing tells how near the number is: somebody else feels it, in Safe Heist.
    explicit SafeCrackerGame(bool hints = true);
    ~SafeCrackerGame() override;

    void start() override;
    void step(const motion_game::Controls& controls) override;
    void draw(lgfx::LGFX_Sprite& canvas) override;
    void drawHint(lgfx::LGFX_Sprite& canvas, float seconds) override;
    bool over() const override
    {
        return _rules.phase() == Phase::Over;
    }
    int score() const override
    {
        return _rules.score();
    }
    std::string summary() const override;
    const Rules& rules() const
    {
        return _rules;
    }
    // Of the last step.
    std::uint8_t events() const
    {
        return _events;
    }

private:
    void playSounds(std::uint8_t events);
    // The parts that do not move, for one safe.
    void drawDoor(lgfx::LGFX_Sprite& canvas, int safe);
    void drawRim(lgfx::LGFX_Sprite& canvas) const;
    void drawCenter(lgfx::LGFX_Sprite& canvas);

    Rules _rules;
    std::unique_ptr<lgfx::LGFX_Sprite> _door;
    std::unique_ptr<lgfx::LGFX_Sprite> _center;
    std::unique_ptr<lgfx::LGFX_Sprite> _label;
    const bool _hints;
    std::uint8_t _events = 0;
    int _door_safe       = 0;
    float _angle         = 0.0F;
    float _pressed_angle = 0.0F;
    float _time          = 0.0F;
    float _siren_after   = 0.0F;
    float _wrong_left    = 0.0F;
    int _last_second     = 0;
    bool _caught         = false;
    particles::Particles<48> _coins;
};

}  // namespace safe_cracker
