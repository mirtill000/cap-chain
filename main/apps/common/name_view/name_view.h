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
#include <string_view>
#include <uitk/short_namespace.hpp>

namespace view {

// Types a name with three buttons: PREV and NEXT turn the wheel, OK takes the character.
// For a password holding OK changes the characters of the wheel.
class NameView {
public:
    NameView(const ListTheme& theme, std::string title, std::size_t maximumSize, std::string name = {});
    // Shown as it is typed, with all the characters of a keyboard. "Done" needs the smallest size.
    static NameView password(const ListTheme& theme, std::string title, std::size_t minimumSize,
                             std::size_t maximumSize);

    enum class Result : std::uint8_t {
        Editing,
        Done,
    };

    Result handleInput(input::KeyEvent event);
    void update(std::uint32_t now);
    std::string name() const;
    void redraw()
    {
        _dirty = true;
    }

private:
    void draw();
    void take();
    void changeSet();
    std::string_view characters() const;
    int wrap(int position) const;
    std::string visibleName(lgfx::LGFX_Sprite& canvas, const void* font, int width) const;
    std::string label(int index) const;
    bool startsWord() const;

    ListTheme _theme;
    std::string _title;
    std::size_t _maximum_size;
    std::string _name;
    std::size_t _minimum_size = 1;
    bool _password            = false;
    // Of the characters of a password.
    std::size_t _set = 0;
    bool _ok_held    = false;
    // Not wrapped, so that the wheel always turns in the direction of the button.
    int _position = 0;
    uitk::AnimateValue _wheel;
    bool _dirty = true;
};

}  // namespace view
