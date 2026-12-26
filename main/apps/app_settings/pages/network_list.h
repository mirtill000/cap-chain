/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "../view/menu/menu_item.h"

#include <apps/common/list_view/list_view.h>

namespace settings {

// The colors of the menus for the shared lists.
inline constexpr ::view::ListTheme NetworkTheme = {
    .background = view::DefaultTheme.background,
    .surface    = view::DefaultTheme.surface,
    .text       = view::DefaultTheme.text,
    .secondary  = view::DefaultTheme.secondaryText,
    .accent     = view::DefaultTheme.accent,
    .track      = view::DefaultTheme.track,
};

}  // namespace settings
