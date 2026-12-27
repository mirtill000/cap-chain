/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

namespace mclog {

template <typename... Arguments>
void tagInfo(const Arguments&...)
{
}
template <typename... Arguments>
void tagWarn(const Arguments&...)
{
}

}  // namespace mclog
