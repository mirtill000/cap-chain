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
inline ::view::ListTheme networkTheme()
{
    const auto& theme = view::currentTheme();
    return {theme.background, theme.surface, theme.text, theme.secondaryText, theme.accent, theme.track};
}

}  // namespace settings
