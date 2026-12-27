/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "service_clues.h"

#include <algorithm>
#include <apps/common/text_view/plain_text.h>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace {

using lan_ports::Identity;
using lan_ports::Service;

constexpr std::size_t LongestLine = 100;

std::string lower(std::string_view text)
{
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return result;
}

bool startsWith(std::string_view text, std::string_view start)
{
    return text.substr(0, start.size()) == start;
}

std::string clean(std::string_view text)
{
    return common::shortened(std::string(common::trimmed(common::plainText(text, false))), LongestLine);
}

// The few that are common in titles.
std::string withoutEntities(std::string text)
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> Entities = {{
        {"&lt;", "<"},
        {"&gt;", ">"},
        {"&quot;", "\""},
        {"&#39;", "'"},
        {"&nbsp;", " "},
        {"&amp;", "&"},
    }};
    for (const auto& [entity, character] : Entities) {
        for (std::size_t at = text.find(entity); at != std::string::npos; at = text.find(entity, at + 1)) {
            text.replace(at, entity.size(), character);
        }
    }
    return text;
}

// Of the headers before the first empty line.
std::string header(const std::string& text, std::string_view name)
{
    std::size_t begin = text.find('\n');
    while (begin != std::string::npos && ++begin < text.size()) {
        const std::size_t end       = text.find('\n', begin);
        const std::string_view line = std::string_view(text).substr(begin, end - begin);
        if (common::trimmed(line).empty()) {
            break;
        }
        if (line.size() > name.size() && line[name.size()] == ':' && lower(line.substr(0, name.size())) == name) {
            return clean(line.substr(name.size() + 1));
        }
        begin = end;
    }
    return "";
}

// Text of the first element with this name, in small letters.
std::string element(const std::string& text, const std::string& small, const std::string& name)
{
    for (std::size_t at = small.find("<" + name); at != std::string::npos; at = small.find("<" + name, at + 1)) {
        const std::size_t after = at + name.size() + 1;
        if (after >= small.size() || (small[after] != '>' && small[after] != ' ')) {
            continue;
        }
        const std::size_t begin = small.find('>', after);
        const std::size_t end   = begin == std::string::npos ? begin : small.find("</", begin);
        return end == std::string::npos ? "" : clean(withoutEntities(text.substr(begin + 1, end - begin - 1)));
    }
    return "";
}

// "O" or "CN" of a subject such as "C=IT, O=Name, CN=device".
std::string subjectPart(const std::string& subject, const std::string& key)
{
    const std::string text = ", " + subject;
    const std::size_t at   = text.find(", " + key + "=");
    if (at == std::string::npos) {
        return "";
    }
    const std::size_t begin = at + key.size() + 3;
    return clean(std::string_view(text).substr(begin, text.find(", ", begin) - begin));
}

void addLine(std::string& details, std::string_view name, const std::string& value)
{
    if (!value.empty()) {
        details += (details.empty() ? "" : "\n") + std::string(name) + ": " + value;
    }
}

std::string joined(const std::string& first, const std::string& second)
{
    if (first.empty() || second.empty()) {
        return first + second;
    }
    // "Sonos" and "Sonos One".
    return startsWith(lower(second), lower(first)) ? second : first + " " + second;
}

Service readWeb(const ServiceAnswer& answer)
{
    const std::string& text   = answer.text;
    const std::string small   = lower(text);
    const std::string title   = element(text, small, "title");
    const std::string server  = header(text, "server");
    const std::string sign_in = header(text, "www-authenticate");
    std::string realm;
    if (const std::size_t at = lower(sign_in).find("realm=\""); at != std::string::npos) {
        realm = clean(std::string_view(sign_in).substr(at + 7, sign_in.find('"', at + 7) - at - 7));
    }
    const std::string organization = subjectPart(answer.certificate, "O");
    const std::string common_name  = subjectPart(answer.certificate, "CN");

    Service service;
    for (const auto& candidate : {title, realm, server, common_name, organization}) {
        if (service.name.empty()) {
            service.name = candidate;
        }
    }
    addLine(service.details, "Title", title);
    addLine(service.details, "Sign in", realm);
    addLine(service.details, "Program", server);
    addLine(service.details, "Made with", header(text, "x-powered-by"));
    addLine(service.details, "Goes to", header(text, "location"));
    addLine(service.details, "Certificate", common_name);
    addLine(service.details, "Signed for", organization);
    if (startsWith(text, "HTTP/") || startsWith(text, "RTSP/")) {
        addLine(service.details, "Answer", clean(std::string_view(text).substr(0, text.find('\n'))));
    }
    return service;
}

Service readUpnp(const std::string& text)
{
    const std::string small = lower(text);
    Service service;
    const std::string name   = element(text, small, "friendlyname");
    const std::string model  = joined(element(text, small, "manufacturer"), element(text, small, "modelname"));
    const std::string about  = element(text, small, "modeldescription");
    const std::string system = header(text, "server");
    service.name             = !name.empty() ? name : (!model.empty() ? model : system);
    addLine(service.details, "Name", name);
    addLine(service.details, "Model", model);
    addLine(service.details, "Version", element(text, small, "modelnumber"));
    addLine(service.details, "About", about);
    addLine(service.details, "Program", system);
    return service;
}

// The first bytes of MySQL: size, number, 10 and the version.
std::string mysqlVersion(const std::string& text)
{
    constexpr std::size_t Begin = 5;
    if (text.size() <= Begin || text[3] != 0 || text[4] != 10) {
        return "";
    }
    const std::string version = clean(std::string_view(text).substr(Begin, text.find('\0', Begin) - Begin));
    return version.find("MariaDB") != std::string::npos ? version : joined("MySQL", version);
}

std::string withoutTelnetOptions(const std::string& text)
{
    std::string result;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (static_cast<unsigned char>(text[index]) == 0xFF) {
            index += 2;
        } else {
            result += text[index];
        }
    }
    return result;
}

Service readBanner(const ServiceAnswer& answer)
{
    Service service;
    if (const std::string version = mysqlVersion(answer.text); !version.empty()) {
        service.name = version;
        addLine(service.details, "Program", version);
        return service;
    }
    const std::string text = answer.port == 23 ? withoutTelnetOptions(answer.text) : answer.text;
    std::string line;
    for (std::size_t begin = 0; begin < text.size() && line.empty();) {
        const std::size_t end = std::min(text.find('\n', begin), text.size());
        line                  = clean(std::string_view(text).substr(begin, end - begin));
        begin                 = end + 1;
    }
    service.name = line;
    if (startsWith(line, "SSH-")) {
        // "SSH-2.0-OpenSSH_9.2p1 Debian-2".
        const std::size_t program = line.find('-', 4);
        service.name              = program == std::string::npos ? line : line.substr(program + 1);
        std::replace(service.name.begin(), service.name.end(), '_', ' ');
    } else if (startsWith(line, "RFB ") && line.size() >= 11) {
        service.name =
            "VNC " + std::to_string(std::atoi(line.c_str() + 4)) + "." + std::to_string(std::atoi(line.c_str() + 8));
    } else if (startsWith(line, "220 ") || startsWith(line, "220-")) {
        service.name = clean(std::string_view(line).substr(4));
    } else if (startsWith(line, "* OK ")) {
        service.name = clean(std::string_view(line).substr(5));
    } else if (startsWith(line, "+OK ")) {
        service.name = clean(std::string_view(line).substr(4));
    }
    addLine(service.details, "Says", line);
    return service;
}

struct Word {
    std::string_view word;
    const char* kind;
    const char* model;
};

// Names that say what the device is, in small letters. Only long or unusual ones, that are not inside other words.
constexpr std::array<Word, 22> Words = {{
    {"fritz!box", "Router", "AVM FRITZ!Box"},
    {"routeros", "Router", "MikroTik"},
    {"openwrt", "Router", "OpenWrt"},
    {"synology", "File storage", "Synology"},
    {"qnap", "File storage", "QNAP"},
    {"truenas", "File storage", "TrueNAS"},
    {"home assistant", "Home Assistant", ""},
    {"proxmox", "Server", "Proxmox"},
    {"philips hue", "Lights", "Philips Hue"},
    {"shellyhttp", "Smart switch", "Shelly"},
    {"tasmota", "Smart switch", "Tasmota"},
    {"esphome", "Smart device", "ESPHome"},
    {"octoprint", "3D printer", "OctoPrint"},
    {"mainsail", "3D printer", "Mainsail"},
    {"hikvision", "Camera", "Hikvision"},
    {"dahua", "Camera", "Dahua"},
    {"reolink", "Camera", "Reolink"},
    {"sonos", "Speaker", "Sonos"},
    {"roku", "TV", "Roku"},
    {"pi-hole", "Server", "Pi-hole"},
    {"raspbian", "Computer", "Raspberry Pi"},
    {"laserjet", "Printer", "HP LaserJet"},
}};

struct DeviceType {
    std::string_view type;
    const char* kind;
};

constexpr std::array<DeviceType, 4> DeviceTypes = {{
    {"device:internetgatewaydevice:", "Router"},
    {"device:mediarenderer:", "TV or speaker"},
    {"device:mediaserver:", "Media server"},
    {"device:printer:", "Printer"},
}};

struct PortClue {
    std::uint16_t port;
    const char* kind;
};

// Ports that few kinds of device use, from the most telling one.
constexpr std::array<PortClue, 11> PortClues = {{
    {62078, "iPhone or iPad"},
    {9100, "Printer"},
    {515, "Printer"},
    {8123, "Home Assistant"},
    {32400, "Media server"},
    {1400, "Speaker"},
    {554, "Camera"},
    {8009, "TV or speaker"},
    {3389, "Windows computer"},
    {135, "Windows computer"},
    {548, "Mac or file storage"},
}};

}  // namespace

namespace lan_ports {

Service readService(const ServiceAnswer& answer)
{
    if (answer.text.empty() && answer.certificate.empty()) {
        return {};
    }
    switch (answer.question) {
        case ServiceQuestion::Web:
        case ServiceQuestion::SecureWeb:
        case ServiceQuestion::Rtsp:
            return readWeb(answer);
        case ServiceQuestion::Upnp:
            return readUpnp(answer.text);
        default:
            return readBanner(answer);
    }
}

Identity identify(const std::vector<std::uint16_t>& ports, const std::vector<ServiceAnswer>& answers, bool router)
{
    Identity identity;
    const auto found = [&identity](const std::string& kind, const std::string& reason) {
        if (identity.kind.empty()) {
            identity.kind   = kind;
            identity.reason = reason;
        }
    };
    if (router) {
        found("Router", "its address is the way out of the network");
    }
    for (const auto& answer : answers) {
        if (answer.question != ServiceQuestion::Upnp) {
            continue;
        }
        const std::string small = lower(answer.text);
        identity.model = joined(element(answer.text, small, "manufacturer"), element(answer.text, small, "modelname"));
        for (const auto& type : DeviceTypes) {
            if (small.find(type.type) != std::string::npos) {
                found(type.kind, "its UPnP description");
            }
        }
    }
    for (const auto& answer : answers) {
        const std::string small = lower(answer.text + "\n" + answer.certificate);
        for (const auto& word : Words) {
            if (small.find(word.word) != std::string::npos) {
                found(word.kind, "the answer of " + (answer.question == ServiceQuestion::Upnp
                                                         ? std::string("UPnP")
                                                         : "port " + std::to_string(answer.port)));
                // Not the model of another program on a device that is already known.
                if (identity.model.empty() && identity.kind == word.kind) {
                    identity.model = word.model;
                }
            }
        }
    }
    for (const auto& clue : PortClues) {
        if (std::find(ports.begin(), ports.end(), clue.port) != ports.end()) {
            found(clue.kind, "open port " + std::to_string(clue.port));
        }
    }
    for (const auto& answer : answers) {
        if (!startsWith(answer.text, "SSH-")) {
            continue;
        }
        const std::string small = lower(answer.text);
        for (const auto* system : {"Ubuntu", "Debian", "FreeBSD", "Windows"}) {
            if (small.find(lower(system)) != std::string::npos) {
                found(std::string(system) + " computer", "the answer of SSH");
            }
        }
        if (small.find("dropbear") != std::string::npos) {
            found("Small Linux device", "the answer of SSH");
        }
    }
    return identity;
}

}  // namespace lan_ports
