/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace remotes {

// Types a name with three buttons: PREV and NEXT turn the wheel, OK takes the character.
class NameView {
public:
    explicit NameView(std::string name = {});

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

    std::string _name;
    // Not wrapped, so that the wheel always turns in the direction of the button.
    int _position = 0;
    uitk::AnimateValue _wheel;
    bool _dirty = true;
};

}  // namespace remotes
