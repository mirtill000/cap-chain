/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <cstddef>
#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace universal {

struct GridButton {
    std::string label;
    std::uint32_t color = 0;
    std::size_t codes   = 0;
};

// The buttons of a remote control, two in each row.
class ButtonGrid {
public:
    ButtonGrid(std::string title, std::vector<GridButton> buttons, std::size_t selected);

    void handleInput(input::KeyEvent event);
    void update(std::uint32_t now);

    std::size_t selected() const
    {
        return _selected;
    }

private:
    struct Place {
        int x = 0;
        int y = 0;
    };

    Place placeOf(std::size_t index) const;
    int tileHeight() const;
    void draw();

    std::string _title;
    std::vector<GridButton> _buttons;
    std::size_t _selected = 0;
    bool _dirty           = true;
    uitk::AnimateValue _x;
    uitk::AnimateValue _y;
};

}  // namespace universal
