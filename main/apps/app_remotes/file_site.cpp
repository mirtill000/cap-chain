/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "file_site.h"

#include "ir_file.h"

#include <algorithm>
#include <apps/common/web/web_page.h>
#include <cctype>
#include <string_view>
#include <utility>

namespace {

using namespace remotes;

constexpr std::string_view PageHead =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>Remotes</title><style>body{font:18px system-ui;background:#ffebd6;color:#7a4a22;max-width:26em;"
    "margin:auto;padding:16px}section{background:#fffbf5;border-radius:16px;margin:0 0 16px;padding:8px 16px 16px}"
    "h1{font-size:20px}a{display:block;color:inherit;padding:10px 0;font-weight:600}input{display:block;width:100%;"
    "box-sizing:border-box;font:inherit;margin:0 0 14px}button{font:inherit;font-weight:600;width:100%;"
    "padding:14px;border:0;border-radius:16px;background:#e9a15f;color:#fff}</style>";

WebReply message(const std::string& title, const std::string& text)
{
    WebReply reply;
    // The form goes back to the first page.
    reply.body = std::string(PageHead) + "<section><h1>" + common::htmlText(title) + "</h1><p>" +
                 common::htmlText(text) + "</p></section><form><button>Back</button></form></html>";
    return reply;
}

std::string fileNameOf(std::string_view name)
{
    std::string result(name);
    std::replace_if(
        result.begin(), result.end(),
        [](char character) { return std::isalnum(static_cast<unsigned char>(character)) == 0 && character != '-'; },
        '_');
    return result + ".ir";
}

void discard(const Remote& remote)
{
    for (const auto& button : remote.buttons) {
        GetHAL().removeIrRawSignal(button.slot);
    }
}

}  // namespace

namespace remotes {

WebReply FileSite::answer(const WebRequest& request)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (request.post) {
        return upload(request);
    }
    // The empty form of a message adds a question mark.
    if (request.path.empty() || request.path == "?") {
        return home();
    }
    // A query keeps the address that cannot be guessed, without a script.
    const std::string& path = request.path;
    for (std::size_t index = 0; index < _book.remotes.size(); ++index) {
        if (path == "?file=" + std::to_string(index)) {
            return download(index);
        }
    }
    WebReply reply;
    reply.found = false;
    return reply;
}

bool FileSite::takeChanges(Book& book)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!std::exchange(_changed, false)) {
        return false;
    }
    book = _book;
    return true;
}

WebReply FileSite::home() const
{
    WebReply reply;
    reply.body = std::string(PageHead) + "<section><h1>Download</h1>";
    bool empty = true;
    for (std::size_t index = 0; index < _book.remotes.size(); ++index) {
        if (!_book.remotes[index].buttons.empty()) {
            empty = false;
            reply.body += "<a href=\"?file=" + std::to_string(index) + "\">" +
                          common::htmlText(_book.remotes[index].name) + "</a>";
        }
    }
    reply.body += empty ? "<p>No remotes yet.</p>" : "";
    reply.body +=
        "</section><section><h1>Add a remote</h1><form method=post enctype=multipart/form-data>"
        "<p>A .ir file, up to 32 buttons.</p><input type=file name=file accept=.ir required>"
        "<button>Add</button></form></section></html>";
    return reply;
}

WebReply FileSite::download(std::size_t remote) const
{
    WebReply reply;
    reply.type     = "application/octet-stream";
    reply.fileName = fileNameOf(_book.remotes[remote].name);
    reply.body     = irFileHeader();
    for (const auto& button : _book.remotes[remote].buttons) {
        IrRawSignal signal;
        if (GetHAL().loadIrRawSignal(button.slot, signal)) {
            reply.body += irFileSignal(button.name, signal);
        }
    }
    return reply;
}

WebReply FileSite::upload(const WebRequest& request)
{
    common::UploadedFile file;
    if (!common::findUploadedFile(request.contentType, request.body, file)) {
        return message("Not added", "Choose a file first.");
    }
    if (_book.remotes.size() >= MaximumRemotes || !findFreeSlot(_book)) {
        return message("Not added", "There is no room for another remote. Delete one first.");
    }

    std::string_view name = file.name;
    if (const std::size_t dot = name.rfind('.'); dot != std::string_view::npos) {
        name = name.substr(0, dot);
    }
    const std::size_t index = _book.remotes.size();
    _book.remotes.push_back({shortName(name, "Imported"), {}});
    int left_out     = 0;
    bool failed      = false;
    const auto store = [&](std::string_view button_name, IrRawSignal signal) {
        auto& buttons   = _book.remotes[index].buttons;
        const auto slot = findFreeSlot(_book);
        if (buttons.size() >= MaximumButtons || !slot) {
            ++left_out;
            return true;
        }
        if (!GetHAL().saveIrRawSignal(*slot, signal)) {
            failed = true;
            return false;
        }
        buttons.push_back({shortName(button_name, "Button"), *slot});
        return true;
    };
    const IrFileResult result = readIrFile(file.content, store);
    const std::size_t count   = _book.remotes[index].buttons.size();
    if (failed || count == 0 || !saveBook(_book)) {
        discard(_book.remotes[index]);
        _book.remotes.pop_back();
        return message("Not added", !result.valid          ? "This is not a .ir file."
                                    : failed || count != 0 ? "The memory is full."
                                                           : "No button of this file can be used.");
    }
    _changed = true;
    std::string text =
        _book.remotes[index].name + ": " + std::to_string(count) + (count == 1 ? " button." : " buttons.");
    if (left_out > 0) {
        text += " No room for " + std::to_string(left_out) + " more.";
    }
    if (result.skipped > 0) {
        text += " Not supported: " + std::to_string(result.skipped) + ".";
    }
    return message("Added", text);
}

}  // namespace remotes
