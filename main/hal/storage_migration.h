/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <functional>

namespace hal::internal {

using MigrationProgress = std::function<void(int percent)>;

// True on the first boot after the move from the 8 MB layout, while the old
// storage area may still hold the user's IR signals and recordings.
bool storageMigrationPending();

// Copy the old files into the mounted storage, without changing the originals.
// A failed copy is repeated on the next boots, three times in all.
bool migrateStorage(const char* storageRoot, const MigrationProgress& onProgress);

}  // namespace hal::internal
