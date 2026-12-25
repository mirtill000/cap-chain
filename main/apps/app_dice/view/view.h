/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <uitk/short_namespace.hpp>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace dice {

inline constexpr std::uint32_t BackgroundColor = 0xFFD3DC;
inline constexpr int MaximumDice               = 4;

class DiceView {
public:
    void init(std::uint32_t now);
    void update(std::uint32_t now);
    void roll(std::uint32_t now);
    // False when the count is out of range.
    bool setCount(int count);
    int count() const
    {
        return _count;
    }
    bool rolling() const
    {
        return _rolling;
    }

private:
    struct Die {
        uitk::AnimateValue x;
        uitk::AnimateValue y;
        uitk::AnimateValue size;
        uitk::AnimateValue angle;
        int value = 1;
    };

    void placeDice(bool teleport);
    void draw(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const;

    std::array<Die, MaximumDice> _dice;
    int _count                    = 2;
    bool _rolling                 = false;
    bool _rolled                  = false;
    bool _dirty                   = true;
    std::uint32_t _roll_started   = 0;
    std::uint32_t _last_face_tick = 0;
    int _settled                  = 0;
};

}  // namespace dice
