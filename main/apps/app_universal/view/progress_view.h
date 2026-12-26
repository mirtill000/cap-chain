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

namespace universal {

struct ProgressContent {
    enum class Sign : std::uint8_t {
        Download,
        Sending,
        Paused,
        Failed,
    };

    Sign sign = Sign::Download;
    std::string title;
    std::string detail;
    std::string hint;
    // Of the whole work, or 0 when it is not known.
    int step  = 0;
    int steps = 0;

    bool operator==(const ProgressContent& other) const
    {
        return sign == other.sign && title == other.title && detail == other.detail && hint == other.hint &&
               step == other.step && steps == other.steps;
    }
};

// Full screen progress while downloading or sending codes.
class ProgressView {
public:
    ProgressView();

    void setContent(ProgressContent content);
    // A wave leaves the sign.
    void pulse(std::uint32_t now);
    void update(std::uint32_t now);

private:
    void draw(std::uint32_t now);
    void drawSign() const;

    ProgressContent _content;
    uitk::AnimateValue _progress;
    std::uint32_t _pulse_at = 0;
    bool _pulsing           = false;
    bool _dirty             = true;
};

}  // namespace universal
