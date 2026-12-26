/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstddef>
#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace view {

// Types a name with three buttons: PREV and NEXT turn the wheel, OK takes the character.
class NameView {
public:
    NameView(const ListTheme& theme, std::string title, std::size_t maximumSize, std::string name = {});

    enum class Result : std::uint8_t {
        Editing,
        Done,
    };

    Result handleInput(input::KeyEvent event);
    void update(std::uint32_t now);
    std::string name() const;

private:
    void draw();
    std::string label(int index) const;
    bool startsWord() const;

    ListTheme _theme;
    std::string _title;
    std::size_t _maximum_size;
    std::string _name;
    // Not wrapped, so that the wheel always turns in the direction of the button.
    int _position = 0;
    uitk::AnimateValue _wheel;
    bool _dirty = true;
};

}  // namespace view
