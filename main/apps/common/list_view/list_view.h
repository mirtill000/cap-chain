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
#include <string_view>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

namespace view {

struct ListTheme {
    std::uint32_t background = 0xFFFFFF;
    std::uint32_t surface    = 0xFFFFFF;
    std::uint32_t text       = 0x000000;
    std::uint32_t secondary  = 0x808080;
    std::uint32_t accent     = 0x808080;
    std::uint32_t track      = 0xD0D0D0;
};

// For the rows that can be ticked. Those have a title only.
enum class ListMark : std::uint8_t {
    None,
    Open,
    Done,
};

struct ListRow {
    std::string title;
    std::string subtitle;
    // Signal bars lit, 0-4. Hidden when negative.
    int bars      = 0;
    ListMark mark = ListMark::None;

    bool operator==(const ListRow& other) const
    {
        return title == other.title && subtitle == other.subtitle && bars == other.bars && mark == other.mark;
    }
};

// Rows of nearby devices whose values keep changing under the selector.
class ListView {
public:
    explicit ListView(const ListTheme& theme);

    void setHeader(std::string header, bool busy);
    void setRows(std::vector<ListRow> rows);
    // Shown in the middle while there are no rows.
    void setMessage(std::string message);

    // True when the event moved the selection.
    bool handleInput(input::KeyEvent event);
    void update(std::uint32_t now);
    void redraw()
    {
        _dirty = true;
    }

    // Without a movement. Call it after setRows().
    void select(std::size_t index);
    std::size_t selected() const
    {
        return _selected;
    }

private:
    void moveCamera();
    void draw(std::uint32_t now);
    void drawRow(lgfx::LGFX_Sprite& canvas, const ListRow& row, int y) const;

    ListTheme _theme;
    std::string _header;
    std::string _message;
    std::vector<ListRow> _rows;
    std::size_t _selected   = 0;
    bool _busy              = false;
    bool _dirty             = true;
    std::uint32_t _drawn_at = 0;
    uitk::AnimateValue _selector_y;
    uitk::AnimateValue _camera_y;
};

// Text with the characters of the fonts only: accents are removed, other characters become '?'.
std::string asciiText(std::string_view text);
// ASCII text no wider than the given width.
std::string fitText(lgfx::LGFX_Sprite& canvas, const void* font, std::string_view text, int width);
void drawSignalBars(lgfx::LGFX_Sprite& canvas, int x, int bottom, int bars, std::uint32_t on, std::uint32_t off);
void drawBusyDot(lgfx::LGFX_Sprite& canvas, int x, int y, std::uint32_t now, std::uint32_t color,
                 std::uint32_t background);
// Bars for a received power in dBm.
int signalBars(int rssi);

}  // namespace view
