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

namespace remotes {

struct StatusContent {
    enum class Kind : std::uint8_t {
        Listening,
        Success,
        Failure,
        Running,
    };

    Kind kind = Kind::Listening;
    std::string title;
    std::string caption;
    // Running only.
    int step  = 0;
    int steps = 0;

    bool operator==(const StatusContent& other) const
    {
        return kind == other.kind && title == other.title && caption == other.caption && step == other.step &&
               steps == other.steps;
    }
};

// Full screen feedback while copying a signal or running a macro.
class StatusView {
public:
    StatusView();

    void setContent(StatusContent content);
    void update(std::uint32_t now);

private:
    void draw(std::uint32_t now);

    StatusContent _content;
    uitk::AnimateValue _pop;
    uitk::AnimateValue _progress;
    bool _dirty             = true;
    std::uint32_t _drawn_at = 0;
};

}  // namespace remotes
