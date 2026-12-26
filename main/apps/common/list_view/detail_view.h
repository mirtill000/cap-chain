/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "list_view.h"

#include <cstdint>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>
#include <utility>
#include <vector>

namespace view {

struct DetailContent {
    std::string name;
    bool received = false;
    int rssi      = 0;
    // Up to four labels with their values.
    std::vector<std::pair<std::string, std::string>> rows;
};

// Signal strength and details of one device of a ListView.
class DetailView {
public:
    explicit DetailView(const ListTheme& theme);

    void setContent(DetailContent content);
    void update(std::uint32_t now);

private:
    void draw(std::uint32_t now);

    ListTheme _theme;
    DetailContent _content;
    uitk::AnimateValue _level;
};

}  // namespace view
