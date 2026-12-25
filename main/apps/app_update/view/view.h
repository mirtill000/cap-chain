/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <vector>

namespace update {

inline constexpr std::uint32_t BackgroundColor = 0xD6EDBE;

struct Content {
    std::string caption;
    std::string title;
    std::vector<std::string> buttons;
    int selected = 0;
    // Negative hides the progress bar.
    int progress = -1;

    bool operator==(const Content& other) const
    {
        return caption == other.caption && title == other.title && buttons == other.buttons &&
               selected == other.selected && progress == other.progress;
    }
};

class UpdateView {
public:
    UpdateView();

    void setContent(Content content);
    void update(std::uint32_t now);

private:
    void draw();

    Content _content;
    uitk::AnimateValue _selector_y;
    uitk::AnimateValue _bar_width;
    bool _dirty = true;
};

}  // namespace update
