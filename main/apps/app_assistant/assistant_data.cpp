/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "assistant_data.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <apps/common/calendar/calendar.h>
#include <apps/common/text_view/plain_text.h>
#include <apps/common/web/web_page.h>
#include <array>
#include <cstdio>

namespace {

using assistant::Command;

constexpr std::size_t MinimumKeySize    = 20;
constexpr std::size_t MaximumKeySize    = 200;
constexpr std::size_t MaximumModelSize  = 60;
constexpr std::size_t MaximumHeardSize  = 160;
constexpr std::size_t MaximumTextSize   = 1500;
constexpr std::size_t MaximumCommands   = 8;
constexpr std::size_t MaximumListed     = 12;
constexpr std::size_t MaximumRemembered = 300;

constexpr std::string_view Instructions =
    "You are the voice assistant of Capitano, a pocket device with a small screen. The audio is a request of its user. "
    "Reply only by calling functions: one for each thing to do, and answer for questions and anything else. Write in "
    "the language of the user, in plain text without Markdown or emoji. An answer has at most 60 words. Never say that "
    "something was done without calling its function. Times are local, with 24 hours. Alarms and reminders ring within "
    "the next 24 hours, or every day: for something on a later day add an item with the day to the todo list. You have "
    "no access to the web nor to what is in the lists: say so when it matters. For the weather call show_weather. In "
    "heard write what the user said, at most 20 words. When the audio has no clear words, call answer and ask to "
    "repeat.";

// One function for each thing that the device can do.
constexpr std::string_view Tools = R"([
{"type":"function","name":"answer","description":"Shows an answer on the screen.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"},"text":{"type":"string"}},"required":["heard","text"]}},
{"type":"function","name":"add_to_list","description":"Adds items to the shopping list or to the things to do.",
"parameters":{"type":"object","properties":{"heard":{"type":"string"},"list":{"type":"string","enum":["shopping","todo"]},
"items":{"type":"array","items":{"type":"string"},"description":"Short names, one for each thing, with the quantity if given"}},
"required":["heard","list","items"]}},
{"type":"function","name":"check_off","description":"Marks items of a list as bought or done.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"},"list":{"type":"string","enum":["shopping","todo"]},
"items":{"type":"array","items":{"type":"string"}}},"required":["heard","list","items"]}},
{"type":"function","name":"show_list","description":"Shows what is in a list or the notes.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"},"list":{"type":"string","enum":["shopping","todo","notes"]}},
"required":["heard","list"]}},
{"type":"function","name":"take_note","description":"Saves a note with the words of the user, tidied up.",
"parameters":{"type":"object","properties":{"heard":{"type":"string"},"text":{"type":"string"}},"required":["heard","text"]}},
{"type":"function","name":"set_alarm","description":"Sets an alarm clock.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"},"hour":{"type":"integer"},"minute":{"type":"integer"},
"repeat":{"type":"string","enum":["once","every_day","weekdays","weekend"]}},"required":["heard","hour","minute","repeat"]}},
{"type":"function","name":"set_reminder","description":"Rings at a time and shows what to remember.",
"parameters":{"type":"object","properties":{"heard":{"type":"string"},"hour":{"type":"integer"},"minute":{"type":"integer"},
"repeat":{"type":"string","enum":["once","every_day","weekdays","weekend"]},
"text":{"type":"string","description":"At most 40 characters"}},"required":["heard","hour","minute","repeat","text"]}},
{"type":"function","name":"start_timer","description":"Starts a countdown. Several can run at once.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"},"minutes":{"type":"integer","description":"From 1 to 99"},
"name":{"type":"string","description":"What it is for, such as Pasta. At most 20 characters, empty if not said"}},
"required":["heard","minutes"]}},
{"type":"function","name":"show_weather","description":"Opens the forecast of the device.","parameters":{"type":"object",
"properties":{"heard":{"type":"string"}},"required":["heard"]}}])";

constexpr std::string_view PageHead =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>Assistant</title><style>body{font:18px system-ui;background:#d5e4fa;color:#2f4a80;max-width:26em;"
    "margin:auto;padding:16px}section{background:#fafcff;border-radius:16px;margin:0 0 16px;padding:8px 16px 16px}"
    "h1{font-size:20px}input{display:block;width:100%;box-sizing:border-box;font:inherit;padding:10px;margin:0 0 14px;"
    "border:2px solid #bbd0f2;border-radius:10px}button{font:inherit;font-weight:600;width:100%;padding:14px;"
    "border:0;border-radius:16px;background:#5f88d0;color:#fff}</style>";

bool isLetterOrDigit(char character)
{
    return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'z') ||
           (character >= 'A' && character <= 'Z');
}

std::string cleanText(const char* text, std::size_t size, bool lines)
{
    std::string plain = common::plainText(text, lines);
    // Bold, when it is written anyway.
    for (std::size_t star = plain.find("**"); star != std::string::npos; star = plain.find("**", star)) {
        plain.erase(star, 2);
    }
    return std::string(common::trimmed(common::shortened(std::string(common::trimmed(plain)), size)));
}

bool parseRepeat(std::string_view text, alarms::Repeat& repeat)
{
    constexpr std::array<std::string_view, 4> Names = {"once", "every_day", "weekdays", "weekend"};
    const auto found                                = std::find(Names.begin(), Names.end(), text);
    repeat                                          = static_cast<alarms::Repeat>(found - Names.begin());
    return found != Names.end();
}

bool parseList(std::string_view text, lists::Kind& kind)
{
    kind = text == "todo" ? lists::Kind::ToDo : lists::Kind::Shopping;
    return text == "todo" || text == "shopping";
}

bool parseCommand(std::string_view name, JsonObjectConst arguments, Command& command)
{
    using Kind = Command::Kind;
    if (name == "answer" || name == "take_note") {
        const bool note = name == "take_note";
        command.kind    = note ? Kind::TakeNote : Kind::Answer;
        command.text    = cleanText(arguments["text"] | "", note ? lists::MaximumNoteSize : MaximumTextSize, true);
        return !command.text.empty();
    }
    if (name == "add_to_list" || name == "check_off") {
        command.kind = name == "check_off" ? Kind::CheckOff : Kind::AddItems;
        for (const auto item : arguments["items"].as<JsonArrayConst>()) {
            std::string text = cleanText(item | "", lists::MaximumItemSize, false);
            if (!text.empty() && command.items.size() < lists::MaximumItems) {
                command.items.push_back(std::move(text));
            }
        }
        return parseList(arguments["list"] | "", command.list) && !command.items.empty();
    }
    if (name == "show_list") {
        const std::string_view list = arguments["list"] | "";
        command.kind                = list == "notes" ? Kind::ShowNotes : Kind::ShowList;
        return list == "notes" || parseList(list, command.list);
    }
    if (name == "set_alarm" || name == "set_reminder") {
        command.kind   = name == "set_alarm" ? Kind::SetAlarm : Kind::SetReminder;
        command.hour   = arguments["hour"] | -1;
        command.minute = arguments["minute"] | -1;
        command.text   = cleanText(arguments["text"] | "", alarms::MaximumReminderSize, false);
        return command.hour >= 0 && command.hour < 24 && command.minute >= 0 && command.minute < 60 &&
               parseRepeat(arguments["repeat"] | "once", command.repeat) &&
               (command.kind == Kind::SetAlarm || !command.text.empty());
    }
    if (name == "start_timer") {
        command.kind    = Kind::StartTimer;
        command.minutes = arguments["minutes"] | 0;
        command.text    = cleanText(arguments["name"] | "", alarms::Timers::MaximumName, false);
        return command.minutes >= 1 && command.minutes <= alarms::MaximumTimerMinutes;
    }
    command.kind = Kind::ShowWeather;
    return name == "show_weather";
}

std::string quoted(const std::string& text)
{
    JsonDocument document;
    document.set(text);
    std::string json;
    serializeJson(document, json);
    return json;
}

std::string under(const std::string& title, const std::vector<std::string>& items)
{
    std::string text = title;
    for (const auto& item : items) {
        text += "\n" + item;
    }
    return text;
}

void addLines(std::string& text, const std::string& more)
{
    text += (text.empty() ? "" : "\n") + more;
}

}  // namespace

namespace assistant {

bool isKey(std::string_view text)
{
    return text.size() >= MinimumKeySize && text.size() <= MaximumKeySize &&
           std::all_of(text.begin(), text.end(), [](char character) {
               return isLetterOrDigit(character) || character == '-' || character == '_' || character == '.';
           });
}

bool isModel(std::string_view text)
{
    return !text.empty() && text.size() <= MaximumModelSize &&
           std::all_of(text.begin(), text.end(), [](char character) {
               return isLetterOrDigit(character) || character == '-' || character == '.';
           });
}

std::string momentText(std::int64_t minutes)
{
    // The first day of 1970 was a Thursday.
    constexpr std::array<const char*, 7> Days    = {"Thursday", "Friday",  "Saturday", "Sunday",
                                                    "Monday",   "Tuesday", "Wednesday"};
    constexpr std::array<const char*, 12> Months = {"January",   "February", "March",    "April",
                                                    "May",       "June",     "July",     "August",
                                                    "September", "October",  "November", "December"};
    const auto day                               = static_cast<std::int32_t>(minutes / (24 * 60));
    const int minute                             = static_cast<int>(minutes % (24 * 60));
    int year                                     = 1970;
    while (common::daysSinceEpoch(year + 1, 1, 1) <= day) {
        ++year;
    }
    int month = 1;
    while (month < 12 && common::daysSinceEpoch(year, month + 1, 1) <= day) {
        ++month;
    }
    char text[64] = {};
    std::snprintf(text, sizeof(text), "%s %d %s %d, %02d:%02d", Days[static_cast<std::size_t>(day % 7)],
                  static_cast<int>(day - common::daysSinceEpoch(year, month, 1) + 1),
                  Months[static_cast<std::size_t>(month - 1)], year, minute / 60, minute % 60);
    return text;
}

RequestText requestText(const std::string& model, std::optional<std::int64_t> minutes,
                        const std::vector<Exchange>& exchanges)
{
    std::string instructions(Instructions);
    instructions += minutes ? "\nNow it is " + momentText(*minutes) + "."
                            : std::string("\nThe clock is not set: no alarms and reminders.");
    if (!exchanges.empty()) {
        instructions += "\nBefore this request:";
        for (const auto& exchange : exchanges) {
            instructions += "\nUser: " + exchange.heard + "\nYou: " + exchange.reply;
        }
    }
    RequestText text;
    text.before = "{\"model\":" + quoted(model) + ",\"store\":false,\"system_instruction\":" + quoted(instructions) +
                  ",\"tools\":" + std::string(Tools) +
                  ",\"generation_config\":{\"tool_choice\":\"any\",\"thinking_level\":\"minimal\","
                  "\"max_output_tokens\":4000},\"input\":[{\"type\":\"audio\",\"mime_type\":\"audio/wav\",\"data\":\"";
    text.after = "\"}]}";
    return text;
}

bool parseReply(const std::string& json, Reply& reply)
{
    // Thoughts and their long signatures are left out.
    JsonDocument filter;
    const auto step    = filter["steps"].add<JsonObject>();
    step["type"]       = true;
    step["name"]       = true;
    step["arguments"]  = true;
    const auto content = step["content"].add<JsonObject>();
    content["text"]    = true;
    JsonDocument document;
    if (deserializeJson(document, json, DeserializationOption::Filter(filter)) != DeserializationError::Ok) {
        return false;
    }
    reply = {};
    for (const auto item : document["steps"].as<JsonArrayConst>()) {
        const std::string_view type = item["type"] | "";
        Command command;
        if (type == "function_call") {
            JsonDocument inner;
            auto arguments = item["arguments"].as<JsonObjectConst>();
            // An object, but a text with one inside is accepted too.
            if (item["arguments"].is<const char*>() &&
                deserializeJson(inner, item["arguments"].as<const char*>()) == DeserializationError::Ok) {
                arguments = inner.as<JsonObjectConst>();
            }
            if (reply.heard.empty()) {
                reply.heard = cleanText(arguments["heard"] | "", MaximumHeardSize, false);
            }
            if (!parseCommand(item["name"] | "", arguments, command)) {
                continue;
            }
        } else if (type == "model_output") {
            std::string text;
            for (const auto part : item["content"].as<JsonArrayConst>()) {
                text += part["text"] | "";
            }
            command.text = cleanText(text.c_str(), MaximumTextSize, true);
            if (command.text.empty()) {
                continue;
            }
        } else {
            continue;
        }
        if (reply.commands.size() < MaximumCommands) {
            reply.commands.push_back(std::move(command));
        }
    }
    return !reply.commands.empty();
}

const char* problemText(int status, const std::string& answer)
{
    if (status == 0) {
        return "No answer from Gemini. Check the connection.";
    }
    // A wrong key has the same status as a wrong request.
    if (status == 401 || status == 403 || answer.find("API_KEY_INVALID") != std::string::npos ||
        answer.find("API key") != std::string::npos) {
        return "Gemini rejected the key. Press NEXT, then Key and model, to change it.";
    }
    switch (status) {
        case 200:
            return "I did not understand. Try with other words.";
        case 402:
            return "The key has run out of credit. Add some in Google AI Studio.";
        case 404:
            return "This model is not available any more. Change it in Key and model.";
        case 429:
            return "Too many requests, or the spending limit was reached. Try later.";
        default:
            return status >= 500 ? "Gemini is busy. Try again in a moment." : "Gemini cannot answer this request.";
    }
}

bool canRetry(int status)
{
    return status == 0 || status == 429 || status >= 500;
}

std::optional<std::string> applyToLists(const Command& command, lists::Lists& lists, bool& changed)
{
    using Kind             = Command::Kind;
    auto& items            = lists.of(command.list);
    const std::string name = lists::kindName(command.list);
    if (command.kind == Kind::AddItems) {
        std::vector<std::string> added;
        std::vector<std::string> already;
        std::vector<std::string> left_out;
        for (const auto& item : command.items) {
            const auto result = lists::addItem(items, item);
            (result == lists::Added::Yes ? added : (result == lists::Added::Already ? already : left_out))
                .push_back(item);
        }
        changed = changed || !added.empty();
        std::string text;
        if (!added.empty()) {
            addLines(text, under("Added to " + name + ":", added));
        }
        if (!already.empty()) {
            addLines(text, under("Already in " + name + ":", already));
        }
        if (!left_out.empty()) {
            addLines(text, under(name + " is full, left out:", left_out));
        }
        return text;
    }
    if (command.kind == Kind::CheckOff) {
        std::vector<std::string> done;
        std::vector<std::string> missing;
        for (const auto& item : command.items) {
            const auto* found = lists::checkOff(items, item);
            (found != nullptr ? done : missing).push_back(found != nullptr ? found->text : item);
        }
        changed = changed || !done.empty();
        std::string text;
        if (!done.empty()) {
            addLines(text, under("Done in " + name + ":", done));
        }
        if (!missing.empty()) {
            addLines(text, under("Not found in " + name + ":", missing));
        }
        return text;
    }
    if (command.kind == Kind::ShowList || command.kind == Kind::ShowNotes) {
        const bool notes = command.kind == Kind::ShowNotes;
        std::vector<std::string> shown;
        std::size_t count = 0;
        const auto show   = [&shown, &count](std::string text) {
            if (++count <= MaximumListed) {
                shown.push_back(std::move(text));
            }
        };
        if (notes) {
            for (const auto& note : lists.notes) {
                show(lists::noteTitle(note));
            }
        } else {
            for (const auto& item : items) {
                if (!item.done) {
                    show(item.text);
                }
            }
        }
        if (count > shown.size()) {
            shown.push_back("and " + std::to_string(count - shown.size()) + " more in Lists");
        }
        const std::string title = notes ? "Notes" : name;
        return count == 0 ? title + ": nothing" : under(title + ":", shown);
    }
    if (command.kind == Kind::TakeNote) {
        const auto result = lists::addNote(lists, command.text);
        changed           = changed || result == lists::Added::Yes;
        if (result == lists::Added::Full) {
            return "There are already " + std::to_string(lists::MaximumNotes) + " notes. Delete one in Lists.";
        }
        return "Note saved:\n" + command.text;
    }
    return std::nullopt;
}

std::string exchangeText(const Reply& reply)
{
    std::string text;
    for (const auto& command : reply.commands) {
        text += text.empty() ? "" : " ";
        text += command.kind == Command::Kind::Answer ? command.text : "(done on the device)";
    }
    // On one line, as the others.
    std::replace(text.begin(), text.end(), '\n', ' ');
    return common::shortened(std::move(text), MaximumRemembered);
}

std::string formPage(const Account& account)
{
    std::string page(PageHead);
    page +=
        "<form method=post><section><h1>Gemini key</h1><p>Create one in Google AI Studio only for this device, "
        "with a spending limit. Google bills it to you.</p><input name=key type=password autocomplete=off "
        "maxlength=200>";
    if (!account.key.empty()) {
        page += "<p>Leave it empty to keep the saved one.</p>";
    }
    page += "</section><section><h1>Model</h1><input name=model autocomplete=off maxlength=60 value=\"" +
            common::htmlText(account.model) + "\"><p>The usual one is " + DefaultModel +
            ".</p></section><button>Save</button></form></html>";
    return page;
}

std::string answerPage(const std::string& problem)
{
    return std::string(PageHead) + "<section><h1>" + (problem.empty() ? "Saved" : "Not saved") + "</h1><p>" +
           (problem.empty() ? "You can close this page." : common::htmlText(problem) + " Go back and try again.") +
           "</p></section></html>";
}

bool applyForm(std::string_view body, Account& account, std::string& problem)
{
    std::string key;
    std::string model;
    problem.clear();
    if (!common::findFormField(body, "key", key) || !common::findFormField(body, "model", model)) {
        problem = "Something is missing.";
        return false;
    }
    key   = std::string(common::trimmed(key));
    model = std::string(common::trimmed(model));
    if (key.empty() ? account.key.empty() : !isKey(key)) {
        problem = "This does not look like a key.";
        return false;
    }
    if (model.empty()) {
        model = DefaultModel;
    }
    if (!isModel(model)) {
        problem = "This does not look like a model.";
        return false;
    }
    if (!key.empty()) {
        account.key = std::move(key);
    }
    account.model = std::move(model);
    return true;
}

}  // namespace assistant
