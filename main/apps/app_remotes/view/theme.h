/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_settings/view/menu/menu_item.h>
#include <apps/common/list_view/list_view.h>
#include <cstdint>

namespace remotes {

inline constexpr std::uint32_t BackgroundColor = 0xFFEBD6;
inline constexpr std::uint32_t SurfaceColor    = 0xFFFBF5;
inline constexpr std::uint32_t TextColor       = 0x7A4A22;
inline constexpr std::uint32_t SecondaryColor  = 0xB07F55;
inline constexpr std::uint32_t AccentColor     = 0xE9A15F;
inline constexpr std::uint32_t TrackColor      = 0xF6CFA6;

inline constexpr settings::view::Theme MenuTheme = {
    .background       = BackgroundColor,
    .surface          = SurfaceColor,
    .surfaceEditing   = AccentColor,
    .text             = TextColor,
    .textEditing      = 0xFFFFFF,
    .secondaryText    = SecondaryColor,
    .selector         = AccentColor,
    .track            = TrackColor,
    .trackEditing     = 0xD08A48,
    .accent           = AccentColor,
    .accentEditing    = SurfaceColor,
    .controlHighlight = 0xFFFFFF,
    .disabledSurface  = 0xF8E4CF,
    .disabledText     = 0xCDAE90,
};

inline constexpr ::view::ListTheme TypingTheme = {
    .background = BackgroundColor,
    .surface    = SurfaceColor,
    .text       = TextColor,
    .secondary  = SecondaryColor,
    .accent     = AccentColor,
    .track      = TrackColor,
};

}  // namespace remotes
