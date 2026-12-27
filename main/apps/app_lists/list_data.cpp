/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "list_data.h"

#include <algorithm>
#include <apps/common/text_view/plain_text.h>
#include <apps/common/web/web_page.h>
#include <utility>

namespace {

constexpr std::array<const char*, lists::KindCount> Fields = {"shopping", "todo"};
constexpr std::array<char, lists::KindCount> Letters       = {'S', 'T'};
constexpr char NoteLetter                                  = 'N';

constexpr std::string_view PageHead =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>Lists</title><style>body{font:18px system-ui;background:#d8f0e0;color:#2f6b4f;max-width:26em;"
    "margin:auto;padding:16px}section{background:#f9fffb;border-radius:16px;margin:0 0 16px;padding:8px 16px 16px}"
    "h1{font-size:20px;margin:8px 0}p{margin:0 0 8px;font-size:15px}textarea{display:block;width:100%;"
    "box-sizing:border-box;font:inherit;padding:10px;border:2px solid #b5dec4;border-radius:10px}button{font:inherit;"
    "font-weight:600;width:100%;padding:14px;border:0;border-radius:16px;background:#4fa37a;color:#fff}</style>";

std::string cleanItem(std::string_view text)
{
    const std::string plain = common::plainText(text, false);
    return std::string(common::trimmed(common::shortened(std::string(common::trimmed(plain)), lists::MaximumItemSize)));
}

std::string cleanNote(std::string_view text)
{
    const std::string plain = common::plainText(text, true);
    return std::string(common::trimmed(common::shortened(std::string(common::trimmed(plain)), lists::MaximumNoteSize)));
}

std::vector<lists::Item>::iterator findItem(std::vector<lists::Item>& items, const std::string& text)
{
    const std::string folded = common::foldedText(text);
    return std::find_if(items.begin(), items.end(),
                        [&folded](const lists::Item& item) { return common::foldedText(item.text) == folded; });
}

std::string_view takeLine(std::string_view& text)
{
    const std::string_view line = text.substr(0, text.find('\n'));
    text.remove_prefix(std::min(line.size() + 1, text.size()));
    return line;
}

std::string textArea(const char* name, int rows, const std::string& text)
{
    // The browser leaves out the first new line.
    return std::string("<textarea name=") + name + " rows=" + std::to_string(rows) + ">\n" + common::htmlText(text) +
           "</textarea></section>";
}

}  // namespace

namespace lists {

const char* kindName(Kind kind)
{
    return kind == Kind::Shopping ? "Shopping" : "To do";
}

std::size_t openCount(const std::vector<Item>& items)
{
    return static_cast<std::size_t>(
        std::count_if(items.begin(), items.end(), [](const Item& item) { return !item.done; }));
}

Added addItem(std::vector<Item>& items, std::string_view text)
{
    std::string clean = cleanItem(text);
    if (clean.empty()) {
        return Added::Empty;
    }
    if (const auto found = findItem(items, clean); found != items.end()) {
        const bool was_done = std::exchange(found->done, false);
        return was_done ? Added::Yes : Added::Already;
    }
    if (items.size() >= MaximumItems) {
        // The oldest one that is done leaves its place.
        const auto done = std::find_if(items.begin(), items.end(), [](const Item& item) { return item.done; });
        if (done == items.end()) {
            return Added::Full;
        }
        items.erase(done);
    }
    items.push_back({std::move(clean), false});
    return Added::Yes;
}

const Item* checkOff(std::vector<Item>& items, std::string_view text)
{
    const std::string clean = cleanItem(text);
    if (clean.empty()) {
        return nullptr;
    }
    auto found = findItem(items, clean);
    if (found == items.end()) {
        const std::string folded = common::foldedText(clean);
        const auto contains      = [&folded](const Item& item) {
            return !item.done && common::foldedText(item.text).find(folded) != std::string::npos;
        };
        if (std::count_if(items.begin(), items.end(), contains) != 1) {
            return nullptr;
        }
        found = std::find_if(items.begin(), items.end(), contains);
    }
    found->done = true;
    return &*found;
}

void removeDone(std::vector<Item>& items)
{
    items.erase(std::remove_if(items.begin(), items.end(), [](const Item& item) { return item.done; }), items.end());
}

void sortItems(std::vector<Item>& items)
{
    std::stable_partition(items.begin(), items.end(), [](const Item& item) { return !item.done; });
}

Added addNote(Lists& lists, std::string_view text)
{
    std::string clean = cleanNote(text);
    if (clean.empty()) {
        return Added::Empty;
    }
    if (std::find(lists.notes.begin(), lists.notes.end(), clean) != lists.notes.end()) {
        return Added::Already;
    }
    if (lists.notes.size() >= MaximumNotes) {
        return Added::Full;
    }
    lists.notes.insert(lists.notes.begin(), std::move(clean));
    return Added::Yes;
}

std::string noteTitle(const std::string& note)
{
    return note.substr(0, note.find('\n'));
}

// "S 0 milk" for each item: list, whether it is done, text. "N first line\nsecond line" for each note.
std::string serialize(const Lists& lists)
{
    std::string text;
    for (std::size_t kind = 0; kind < KindCount; ++kind) {
        for (const auto& item : lists.items[kind]) {
            text += Letters[kind];
            text += item.done ? " 1 " : " 0 ";
            text += item.text + "\n";
        }
    }
    for (const auto& note : lists.notes) {
        text += NoteLetter;
        text += ' ';
        for (const char character : note) {
            if (character == '\n') {
                text += "\\n";
            } else if (character == '\\') {
                text += "\\\\";
            } else {
                text += character;
            }
        }
        text += '\n';
    }
    return text;
}

Lists parse(std::string_view text)
{
    Lists lists;
    while (!text.empty()) {
        const std::string_view line = takeLine(text);
        if (line.size() > 2 && line[0] == NoteLetter && line[1] == ' ') {
            std::string note;
            for (std::size_t index = 2; index < line.size(); ++index) {
                if (line[index] == '\\' && index + 1 < line.size()) {
                    ++index;
                    note += line[index] == 'n' ? '\n' : line[index];
                } else {
                    note += line[index];
                }
            }
            note = cleanNote(note);
            if (!note.empty() && lists.notes.size() < MaximumNotes) {
                lists.notes.push_back(std::move(note));
            }
            continue;
        }
        for (std::size_t kind = 0; kind < KindCount; ++kind) {
            if (line.size() > 4 && line[0] == Letters[kind] && line[1] == ' ' && line[3] == ' ' &&
                (line[2] == '0' || line[2] == '1')) {
                std::string item = cleanItem(line.substr(4));
                if (!item.empty() && lists.items[kind].size() < MaximumItems) {
                    lists.items[kind].push_back({std::move(item), line[2] == '1'});
                }
            }
        }
    }
    return lists;
}

std::string formPage(const Lists& lists)
{
    std::string page(PageHead);
    page += "<form method=post>";
    for (std::size_t kind = 0; kind < KindCount; ++kind) {
        std::string text;
        for (const auto& item : lists.items[kind]) {
            text += item.text + "\n";
        }
        page += std::string("<section><h1>") + kindName(static_cast<Kind>(kind)) +
                "</h1><p>One on each line. What is ticked stays ticked.</p>";
        page += textArea(Fields[kind], 8, text);
    }
    std::string notes;
    for (const auto& note : lists.notes) {
        notes += (notes.empty() ? "" : "\n---\n") + note;
    }
    page += "<section><h1>Notes</h1><p>A line with --- between two notes.</p>";
    page += textArea("notes", 8, notes);
    page += "<button>Save</button></form></html>";
    return page;
}

std::string answerPage(bool success)
{
    return std::string(PageHead) + "<section><h1>" + (success ? "Saved" : "Not saved") + "</h1><p>" +
           (success ? "You can close this page."
                    : "Too much text: at most 40 lines for each list and 20 notes. Go back and try again.") +
           "</p></section></html>";
}

bool applyForm(std::string_view body, Lists& lists)
{
    Lists changed;
    for (std::size_t kind = 0; kind < KindCount; ++kind) {
        std::string value;
        if (!common::findFormField(body, Fields[kind], value)) {
            return false;
        }
        std::vector<Item> before = lists.items[kind];
        std::string_view text    = value;
        while (!text.empty()) {
            const std::string line(takeLine(text));
            const Added added = addItem(changed.items[kind], line);
            if (added == Added::Full) {
                return false;
            }
        }
        for (auto& item : changed.items[kind]) {
            const auto old = findItem(before, item.text);
            item.done      = old != before.end() && old->done;
        }
    }
    std::string value;
    if (!common::findFormField(body, "notes", value)) {
        return false;
    }
    std::string_view text = value;
    std::vector<std::string> notes(1);
    while (!text.empty()) {
        const std::string_view line = takeLine(text);
        if (common::trimmed(line) == "---") {
            notes.emplace_back();
        } else {
            notes.back() += std::string(line) + "\n";
        }
    }
    // The last one is added first: each goes before the others.
    for (auto note = notes.rbegin(); note != notes.rend(); ++note) {
        if (addNote(changed, *note) == Added::Full) {
            return false;
        }
    }
    lists = std::move(changed);
    return true;
}

}  // namespace lists
