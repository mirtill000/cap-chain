/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/list_view/list_view.h>
#include <cstdint>
#include <hal/hal.h>
#include <smooth_ui_toolkit.hpp>
#include <string>
#include <uitk/short_namespace.hpp>

namespace wifi_scan {

inline constexpr ::view::ListTheme Theme = {
    .background = 0xD9F3F7,
    .surface    = 0xF8FEFF,
    .text       = 0x1E5F6E,
    .secondary  = 0x5593A0,
    .accent     = 0x5CC6D8,
    .track      = 0xCDE6EB,
};

class DetailView {
public:
    DetailView();

    void setNetwork(std::string name, std::string security, const WifiNetwork& network, int accessPoints,
                    bool received);
    void update(std::uint32_t now);

private:
    void draw(std::uint32_t now);

    std::string _name;
    std::string _security;
    WifiNetwork _network;
    int _access_points = 0;
    bool _received     = false;
    uitk::AnimateValue _level;
};

}  // namespace wifi_scan
