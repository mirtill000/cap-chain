/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "remote_book.h"

#include <cstddef>
#include <mutex>

namespace remotes {

inline constexpr std::size_t MaximumUpload = 160 * 1024;

// Pages to download remotes as files and to add new ones. Used by the task of the web server.
class FileSite {
public:
    explicit FileSite(Book book) : _book(std::move(book))
    {
    }

    WebReply answer(const WebRequest& request);
    // True when a remote was added since the last call.
    bool takeChanges(Book& book);

private:
    WebReply home() const;
    WebReply download(std::size_t remote) const;
    WebReply upload(const WebRequest& request);

    std::mutex _mutex;
    Book _book;
    bool _changed = false;
};

}  // namespace remotes
