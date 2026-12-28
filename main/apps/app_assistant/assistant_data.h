/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/app_alarms/alarm_rules.h>
#include <apps/app_lists/list_data.h>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// What goes to Gemini and what comes back. No dependency on the hardware.
namespace assistant {

inline constexpr char DefaultModel[] = "gemini-3.5-flash-lite";
inline constexpr char Address[]      = "https://generativelanguage.googleapis.com/v1beta/interactions";
// Of the format of requests and answers, so that a newer one does not break this.
inline constexpr char Revision[]               = "2026-05-20";
inline constexpr std::size_t MaximumAnswerSize = 64 * 1024;
inline constexpr std::size_t MaximumExchanges  = 3;

bool isKey(std::string_view text);
bool isModel(std::string_view text);

// A question already answered, to understand the next one.
struct Exchange {
    std::string heard;
    std::string reply;
};

// The request is a text, the sound in base 64 and another text.
struct RequestText {
    std::string before;
    std::string after;
};

// Without a clock the minutes, of local time from 1970, are missing.
RequestText requestText(const std::string& model, std::optional<std::int64_t> minutes,
                        const std::vector<Exchange>& exchanges);
// "Sunday 27 December 2026, 14:05".
std::string momentText(std::int64_t minutes);

struct Command {
    enum class Kind : std::uint8_t {
        Answer,
        AddItems,
        CheckOff,
        ShowList,
        ShowNotes,
        TakeNote,
        SetAlarm,
        SetReminder,
        StartTimer,
        ShowWeather,
    };

    Kind kind        = Kind::Answer;
    lists::Kind list = lists::Kind::Shopping;
    std::vector<std::string> items;
    // Of an answer, a note or a reminder, or the name of a timer.
    std::string text;
    int hour              = 0;
    int minute            = 0;
    alarms::Repeat repeat = alarms::Repeat::Once;
    // Of a timer.
    int minutes = 0;
};

struct Reply {
    // The question as it was understood.
    std::string heard;
    std::vector<Command> commands;
};

// Only what is complete and makes sense is kept. False when nothing is left.
bool parseReply(const std::string& json, Reply& reply);
// A short reason for an answer without a reply. The status is 0 when nothing arrived.
const char* problemText(int status, const std::string& answer);
// Sending the same again can work.
bool canRetry(int status);

// Does what concerns the lists and tells it. Nothing for the other commands.
std::optional<std::string> applyToLists(const Command& command, lists::Lists& lists, bool& changed);
// For the next question, without what is in the lists.
std::string exchangeText(const Reply& reply);

/* ---------------------------------- Phone --------------------------------- */

struct Account {
    std::string key;
    std::string model = DefaultModel;
};

// The saved key is never shown.
std::string formPage(const Account& account);
std::string answerPage(const std::string& problem);
// An empty key keeps the saved one. The problem is empty when all is well.
bool applyForm(std::string_view body, Account& account, std::string& problem);

}  // namespace assistant
