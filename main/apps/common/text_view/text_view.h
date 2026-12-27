/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/key_manager/key_manager.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace view {

// A long text on a card. PREV and NEXT scroll it.
class TextView {
public:
    explicit TextView(const ListTheme& theme);

    // The text can have new lines and accents. The hint is below the card.
    void show(std::string header, const std::string& text, std::string hint);
    void setHint(std::string hint);

    // True when the event moved the text.
    bool handleInput(input::KeyEvent event);
    void update(std::uint32_t now);
    bool atTop() const
    {
        return _first == 0;
    }
    void redraw()
    {
        _dirty = true;
    }

private:
    int lastFirst() const;
    void draw();

    ListTheme _theme;
    std::string _header;
    std::string _hint;
    std::vector<std::string> _lines;
    // The line at the top of the card.
    int _first = 0;
    uitk::AnimateValue _scroll;
    bool _dirty = true;
};

// Lines no wider than the width. Words longer than a line are cut.
std::vector<std::string> wrapText(lgfx::LGFX_Sprite& canvas, const void* font, const std::string& text, int width);
// Text with accents, as from plainText(), no wider than the width.
std::string fitPlainText(lgfx::LGFX_Sprite& canvas, const void* font, const std::string& text, int width);

}  // namespace view
