/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "qr_data.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cstddef>
#include <string_view>

namespace qr {

namespace {

struct Limits {
    const char* field;
    std::size_t size;
    std::string Codes::*value;
};

constexpr std::array<Limits, 6> Fields = {{
    {"ssid", 32, &Codes::wifiName},
    {"password", 63, &Codes::wifiPassword},
    {"name", 48, &Codes::contactName},
    {"phone", 24, &Codes::contactPhone},
    {"email", 64, &Codes::contactEmail},
    {"link", 200, &Codes::link},
}};

std::string escaped(std::string_view text, std::string_view special)
{
    std::string result;
    for (const char character : text) {
        if (special.find(character) != std::string_view::npos) {
            result += '\\';
        }
        result += character;
    }
    return result;
}

std::string html(std::string_view text)
{
    std::string result;
    for (const char character : text) {
        switch (character) {
            case '&':
                result += "&amp;";
                break;
            case '<':
                result += "&lt;";
                break;
            case '>':
                result += "&gt;";
                break;
            case '"':
                result += "&quot;";
                break;
            case '\'':
                result += "&#39;";
                break;
            default:
                result += character;
                break;
        }
    }
    return result;
}

int hexValue(char digit)
{
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    if (digit >= 'a' && digit <= 'f') {
        return digit - 'a' + 10;
    }
    return digit >= 'A' && digit <= 'F' ? digit - 'A' + 10 : -1;
}

std::string decoded(std::string_view text)
{
    std::string result;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] == '+') {
            result += ' ';
        } else if (text[index] == '%' && index + 2 < text.size() && hexValue(text[index + 1]) >= 0 &&
                   hexValue(text[index + 2]) >= 0) {
            result += static_cast<char>(hexValue(text[index + 1]) * 16 + hexValue(text[index + 2]));
            index += 2;
        } else {
            result += text[index];
        }
    }
    return result;
}

bool findField(std::string_view body, std::string_view name, std::string& value)
{
    while (!body.empty()) {
        const auto end              = std::min(body.find('&'), body.size());
        const std::string_view pair = body.substr(0, end);
        if (pair.size() > name.size() && pair.substr(0, name.size()) == name && pair[name.size()] == '=') {
            value = decoded(pair.substr(name.size() + 1));
            return true;
        }
        body.remove_prefix(std::min(end + 1, body.size()));
    }
    return false;
}

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(' ');
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(' ') - first + 1);
}

bool startsWith(std::string_view text, std::string_view prefix)
{
    return text.substr(0, prefix.size()) == prefix;
}

constexpr std::string_view PageHead =
    "<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
    "<title>QR</title><style>body{font:18px system-ui;background:#e4daf6;color:#4e3a7c;max-width:26em;margin:auto;"
    "padding:16px}fieldset{border:0;background:#fbf8ff;border-radius:16px;margin:0 0 16px;padding:8px 16px 16px}"
    "legend{font-weight:600;padding-top:16px}label{display:block;margin-top:10px}input:not([type=checkbox]){"
    "display:block;width:100%;box-sizing:border-box;font:inherit;padding:10px;border:2px solid #cfc0ec;"
    "border-radius:10px}button{font:inherit;font-weight:600;width:100%;padding:14px;border:0;border-radius:16px;"
    "background:#9b7fd4;color:#fff}</style>";

}  // namespace

std::string wifiText(const Codes& codes)
{
    if (codes.wifiName.empty()) {
        return {};
    }
    constexpr std::string_view Special = "\\;,:\"";
    const std::string name             = escaped(codes.wifiName, Special);
    if (codes.wifiPassword.empty()) {
        return "WIFI:T:nopass;S:" + name + ";;";
    }
    return "WIFI:T:WPA;S:" + name + ";P:" + escaped(codes.wifiPassword, Special) + ";;";
}

std::string contactText(const Codes& codes)
{
    if (codes.contactName.empty()) {
        return {};
    }
    constexpr std::string_view Special = "\\;,";
    const std::string name             = escaped(codes.contactName, Special);
    std::string text                   = "BEGIN:VCARD\r\nVERSION:3.0\r\nN:" + name + "\r\nFN:" + name + "\r\n";
    if (!codes.contactPhone.empty()) {
        text += "TEL:" + escaped(codes.contactPhone, Special) + "\r\n";
    }
    if (!codes.contactEmail.empty()) {
        text += "EMAIL:" + escaped(codes.contactEmail, Special) + "\r\n";
    }
    return text + "END:VCARD";
}

std::string linkText(const Codes& codes)
{
    return codes.link;
}

std::string save(const Codes& codes)
{
    JsonDocument document;
    for (const auto& field : Fields) {
        document[field.field] = codes.*field.value;
    }
    std::string json;
    serializeJson(document, json);
    return json;
}

Codes load(const std::string& json)
{
    Codes codes;
    JsonDocument document;
    if (!json.empty() && deserializeJson(document, json) == DeserializationError::Ok) {
        for (const auto& field : Fields) {
            codes.*field.value = document[field.field] | "";
        }
    }
    return codes;
}

std::string formPage(const Codes& codes)
{
    const auto input = [](const char* label, const char* name, const char* type, const std::string& value) {
        const auto field = std::find_if(Fields.begin(), Fields.end(),
                                        [name](const Limits& other) { return std::string_view(other.field) == name; });
        return std::string("<label>") + label + "<input autocomplete=off name=" + name + " type=" + type +
               " maxlength=" + std::to_string(field->size) + " value=\"" + html(value) + "\"></label>";
    };
    std::string page(PageHead);
    page += "<form method=post><fieldset><legend>Guest Wi-Fi</legend>";
    page += input("Network name", "ssid", "text", codes.wifiName);
    page += input("Password", "password", "text", "");
    if (!codes.wifiPassword.empty()) {
        page += "<p>Leave the password empty to keep the saved one.</p>";
    }
    page += "<label><input type=checkbox name=open value=1> No password</label>";
    page += "</fieldset><fieldset><legend>Contact</legend>";
    page += input("Name", "name", "text", codes.contactName);
    page += input("Phone", "phone", "tel", codes.contactPhone);
    page += input("Email", "email", "email", codes.contactEmail);
    page += "</fieldset><fieldset><legend>Link</legend>";
    page += input("Address", "link", "text", codes.link);
    page += "</fieldset><button>Save</button></form></html>";
    return page;
}

std::string answerPage(bool success, const std::string& problem)
{
    return std::string(PageHead) + "<h1>" + (success ? "Saved" : "Not saved") + "</h1><p>" +
           (success ? "You can close this page." : html(problem) + " Go back and try again.") + "</p></html>";
}

bool applyForm(const std::string& body, Codes& codes, std::string& problem)
{
    Codes result;
    for (const auto& field : Fields) {
        std::string value;
        if (!findField(body, field.field, value)) {
            problem = "Something is missing.";
            return false;
        }
        const bool is_password = field.value == &Codes::wifiPassword;
        // Spaces around a password or a network name can be part of it.
        if (!is_password && field.value != &Codes::wifiName) {
            value = trimmed(value);
        }
        if (value.size() > field.size) {
            problem = "Too long: " + std::string(field.field) + ".";
            return false;
        }
        if (std::any_of(value.begin(), value.end(),
                        [](char character) { return static_cast<unsigned char>(character) < 0x20; })) {
            problem = "Not valid: " + std::string(field.field) + ".";
            return false;
        }
        result.*field.value = std::move(value);
    }

    std::string open;
    if (findField(body, "open", open) || result.wifiName.empty()) {
        result.wifiPassword.clear();
    } else if (result.wifiPassword.empty()) {
        if (codes.wifiPassword.empty()) {
            problem = "Type the Wi-Fi password, or choose No password.";
            return false;
        }
        result.wifiPassword = codes.wifiPassword;
    } else if (result.wifiPassword.size() < 8) {
        problem = "A Wi-Fi password has at least 8 characters.";
        return false;
    }
    if (result.contactName.empty() && (!result.contactPhone.empty() || !result.contactEmail.empty())) {
        problem = "Type the name of the contact.";
        return false;
    }
    if (!result.link.empty() && result.link.find("://") == std::string::npos && !startsWith(result.link, "mailto:") &&
        !startsWith(result.link, "tel:")) {
        result.link = "https://" + result.link;
    }
    for (const auto& text : {wifiText(result), contactText(result), linkText(result)}) {
        if (!text.empty() && versionFor(text.size()) == 0) {
            problem = "Too long for a code that can be read.";
            return false;
        }
    }
    codes = std::move(result);
    return true;
}

int versionFor(std::size_t size)
{
    // Bytes of data with error correction L. Larger codes are too dense for the display.
    constexpr std::array<std::size_t, 10> Capacities = {17, 32, 53, 78, 106, 134, 154, 192, 230, 271};
    for (std::size_t index = 0; index < Capacities.size(); ++index) {
        if (size <= Capacities[index]) {
            return static_cast<int>(index) + 1;
        }
    }
    return 0;
}

}  // namespace qr
