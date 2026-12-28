/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <ArduinoJson.h>
#include <apps/app_assistant/assistant_data.h>
#include <apps/app_assistant/spoken_request.h>
#include <apps/common/calendar/calendar.h>
#include <cmath>

using namespace assistant;

namespace {

std::vector<std::uint8_t> fromBase64(const std::string& text)
{
    const std::string digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<std::uint8_t> bytes;
    unsigned value = 0;
    int bits       = 0;
    for (const char character : text) {
        if (character == '=') {
            break;
        }
        value = value << 6U | static_cast<unsigned>(digits.find(character));
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(static_cast<std::uint8_t>(value >> bits));
        }
    }
    return bytes;
}

void testBase64()
{
    const auto encoded = [](const std::string& text) {
        std::string result;
        appendBase64(reinterpret_cast<const std::uint8_t*>(text.data()), text.size(), result);
        return result;
    };
    CHECK(encoded("").empty());
    CHECK(encoded("f") == "Zg==");
    CHECK(encoded("fo") == "Zm8=");
    CHECK(encoded("foobar") == "Zm9vYmFy");
}

void testSound(int milliseconds, std::uint32_t rate)
{
    auto clip       = std::make_shared<audio::AdpcmClip>(rate);
    const int count = static_cast<int>(static_cast<std::int64_t>(rate) * milliseconds / 1000);
    for (int index = 0; index < count; ++index) {
        const auto sample = static_cast<std::int16_t>(8000.0 * std::sin(index * 2.0 * 3.14159265 * 300.0 / rate));
        clip->add(&sample, 1);
    }
    clip->finish(0);
    const auto text = requestText("a-model", std::nullopt, {});
    SpokenRequest request(clip, text.before, text.after);
    const std::size_t size = request.size();
    std::string body;
    std::string part;
    while (request.next(part)) {
        CHECK(part.size() <= 8192);
        body += part;
    }
    CHECK(body.size() == size && request.size() == size);
    JsonDocument document;
    CHECK(deserializeJson(document, body) == DeserializationError::Ok);
    CHECK(document["store"] == false);
    CHECK(document["model"] == "a-model");
    CHECK(document["tools"].size() == 9);
    CHECK(document["input"][0]["mime_type"] == "audio/wav");
    const auto wav     = fromBase64(document["input"][0]["data"].as<std::string>());
    const auto samples = static_cast<std::uint32_t>(std::uint64_t{clip->info().samples()} * 16000 / rate);
    CHECK(wav.size() == 44 + samples * 2);
    CHECK(std::string(wav.begin(), wav.begin() + 4) == "RIFF" && wav[24] == 0x80 && wav[25] == 0x3E);
    // Still the same note, in every point.
    double worst = 0.0;
    for (std::uint32_t index = 200; index < samples; ++index) {
        const auto value = static_cast<std::int16_t>(wav[44 + index * 2] | wav[45 + index * 2] << 8);
        worst = std::max(worst, std::abs(value - 8000.0 * std::sin(index * 2.0 * 3.14159265 * 300.0 / 16000)));
    }
    CHECK(worst < 700.0);
}

void testRequest()
{
    CHECK(momentText(std::int64_t{common::daysSinceEpoch(2026, 12, 27)} * 1440 + 14 * 60 + 5) ==
          "Sunday 27 December 2026, 14:05");
    CHECK(momentText(std::int64_t{common::daysSinceEpoch(2028, 2, 29)} * 1440) == "Tuesday 29 February 2028, 00:00");
    CHECK(momentText(0) == "Thursday 1 January 1970, 00:00");
    const auto text = requestText("m", std::int64_t{0}, {{"a \"b\"", "c\\d"}});
    JsonDocument document;
    CHECK(deserializeJson(document, text.before + text.after) == DeserializationError::Ok);
    const std::string instructions = document["system_instruction"];
    CHECK(instructions.find("Thursday 1 January") != std::string::npos);
    CHECK(instructions.find("User: a \"b\"\nYou: c\\d") != std::string::npos);
}

void testReply()
{
    Reply reply;
    CHECK(parseReply(R"({"status":"requires_action","steps":[{"type":"thought","signature":"abc"},
        {"type":"function_call","id":"1","name":"add_to_list","arguments":{"heard":"milk and eggs","list":"shopping",
        "items":["Milk"," ","6 eggs"]}},
        {"type":"function_call","name":"start_timer","arguments":{"heard":"x","minutes":10}}]})",
                     reply));
    CHECK(reply.heard == "milk and eggs");
    CHECK(reply.commands.size() == 2);
    CHECK(reply.commands[0].kind == Command::Kind::AddItems && reply.commands[0].items.size() == 2);
    CHECK(reply.commands[1].kind == Command::Kind::StartTimer && reply.commands[1].minutes == 10 &&
          reply.commands[1].text.empty());
    CHECK(exchangeText(reply) == "(done on the device) (done on the device)");

    // What does not make sense is left out.
    const auto valid = [](const std::string& name, const std::string& arguments) {
        Reply one;
        return parseReply(
            "{\"steps\":[{\"type\":\"function_call\",\"name\":\"" + name + "\",\"arguments\":" + arguments + "}]}",
            one);
    };
    CHECK(valid("set_alarm", R"({"hour":7,"minute":30,"repeat":"weekdays"})"));
    CHECK(valid("set_alarm", R"({"hour":7,"minute":30})"));
    CHECK(valid("set_alarm", R"("{\"hour\":7,\"minute\":30}")"));
    CHECK(!valid("set_alarm", R"({"hour":24,"minute":0})"));
    CHECK(!valid("set_alarm", R"({"hour":"seven","minute":0})"));
    CHECK(!valid("set_alarm", R"({"hour":7})"));
    CHECK(!valid("set_alarm", R"({"hour":7,"minute":0,"repeat":"monthly"})"));
    CHECK(!valid("set_reminder", R"({"hour":7,"minute":0,"repeat":"once"})"));
    CHECK(valid("set_reminder", R"({"hour":7,"minute":0,"repeat":"once","text":"x"})"));
    Reply named;
    CHECK(parseReply(R"({"steps":[{"type":"function_call","name":"start_timer",
        "arguments":{"minutes":9,"name":"Pasta for the whole family"}}]})",
                     named));
    CHECK(named.commands[0].text.rfind("Pasta for", 0) == 0 &&
          named.commands[0].text.size() <= alarms::Timers::MaximumName);
    CHECK(!valid("start_timer", R"({"minutes":0})"));
    CHECK(!valid("start_timer", R"({"minutes":100})"));
    CHECK(!valid("add_to_list", R"({"list":"shopping","items":[]})"));
    CHECK(!valid("add_to_list", R"({"list":"other","items":["a"]})"));
    CHECK(!valid("add_to_list", R"({"list":"todo","items":"a"})"));
    CHECK(valid("show_list", R"({"list":"notes"})"));
    CHECK(!valid("show_list", "{}"));
    CHECK(!valid("answer", R"({"text":""})"));
    CHECK(!valid("answer", "null"));
    CHECK(!valid("open_door", "{}"));

    CHECK(parseReply(
        R"({"steps":[{"type":"model_output","content":[{"type":"text","text":"**Ciao** \ud83d\ude00"}]}]})", reply));
    CHECK(reply.commands[0].kind == Command::Kind::Answer && reply.commands[0].text == "Ciao");
    CHECK(!parseReply("", reply));
    CHECK(!parseReply("[]", reply));
    CHECK(!parseReply(R"({"steps":[]})", reply));
    CHECK(!parseReply(R"({"steps":)", reply));
}

void testProblems()
{
    const std::string wrong_key = R"([{"error":{"code":400,"details":[{"reason":"API_KEY_INVALID"}]}}])";
    CHECK(std::string(problemText(400, wrong_key)) == problemText(403, ""));
    CHECK(std::string(problemText(400, "{}")) != problemText(403, ""));
    CHECK(canRetry(0) && canRetry(503) && canRetry(429) && !canRetry(400) && !canRetry(200));
}

void testLists()
{
    lists::Lists lists;
    bool changed = false;
    Command add;
    add.kind  = Command::Kind::AddItems;
    add.items = {"Milk", "Eggs"};
    CHECK(applyToLists(add, lists, changed) == "Added to Shopping:\nMilk\nEggs");
    CHECK(changed);
    changed   = false;
    add.items = {"milk"};
    CHECK(applyToLists(add, lists, changed) == "Already in Shopping:\nmilk");
    CHECK(!changed);
    add.kind  = Command::Kind::CheckOff;
    add.items = {"milk", "bread"};
    CHECK(applyToLists(add, lists, changed) == "Done in Shopping:\nMilk\nNot found in Shopping:\nbread");
    CHECK(changed);
    add.kind = Command::Kind::ShowList;
    CHECK(applyToLists(add, lists, changed) == "Shopping:\nEggs");
    add.list = lists::Kind::ToDo;
    CHECK(applyToLists(add, lists, changed) == "To do: nothing");
    add.kind = Command::Kind::TakeNote;
    add.text = "a\nb";
    CHECK(applyToLists(add, lists, changed) == "Note saved:\na\nb");
    add.kind = Command::Kind::ShowNotes;
    CHECK(applyToLists(add, lists, changed) == "Notes:\na");
    add.kind = Command::Kind::StartTimer;
    CHECK(!applyToLists(add, lists, changed));
}

void testForm()
{
    Account account;
    std::string problem;
    CHECK(!applyForm("key=&model=", account, problem) && !problem.empty());
    CHECK(!applyForm("key=short&model=", account, problem));
    CHECK(!applyForm("key=0123456789012345678%0D%0A9x&model=", account, problem));
    CHECK(applyForm("key=+0123456789-abcdefgh_x.y+&model=", account, problem) && problem.empty());
    CHECK(account.key == "0123456789-abcdefgh_x.y" && account.model == DefaultModel);
    CHECK(applyForm("key=&model=another-1.0", account, problem));
    CHECK(account.key == "0123456789-abcdefgh_x.y" && account.model == "another-1.0");
    CHECK(!applyForm("key=&model=a%2Fb", account, problem));
    CHECK(formPage(account).find(account.key) == std::string::npos);
}

}  // namespace

int main()
{
    testBase64();
    testSound(1500, 22050);
    testSound(3010, 16000);
    testSound(700, 48000);
    testSound(300, 8000);
    testRequest();
    testReply();
    testProblems();
    testLists();
    testForm();
    return finish();
}
