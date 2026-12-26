/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "mdns_message.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>

namespace {

constexpr std::uint16_t TypeA         = 1;
constexpr std::uint16_t TypePtr       = 12;
constexpr std::uint16_t TypeTxt       = 16;
constexpr std::uint16_t ClassInternet = 1;
constexpr std::size_t HeaderSize      = 12;
constexpr std::size_t MaximumNameSize = 64;
constexpr std::size_t MaximumRecords  = 64;
constexpr int MaximumJumps            = 16;

constexpr int HostRank     = 1;
constexpr int InstanceRank = 2;
constexpr int FriendlyRank = 3;

struct Service {
    std::string_view type;
    std::string_view kind;
    // Whether the name of the service was chosen by the user or by the maker.
    bool readable = false;
};

// In order of preference for the kind of the device.
constexpr std::array<Service, 10> Services = {{
    {"_googlecast._tcp", "Cast", false},
    {"_airplay._tcp", "AirPlay", true},
    {"_ipp._tcp", "Printer", true},
    {"_printer._tcp", "Printer", true},
    {"_hap._tcp", "HomeKit", true},
    {"_spotify-connect._tcp", "Speaker", false},
    {"_smb._tcp", "Files", true},
    {"_workstation._tcp", "Computer", false},
    {"_ssh._tcp", "Computer", true},
    {"_http._tcp", "Web page", true},
}};

using Labels = std::vector<std::string>;

void add16(std::vector<std::uint8_t>& packet, std::uint16_t value)
{
    packet.push_back(static_cast<std::uint8_t>(value >> 8U));
    packet.push_back(static_cast<std::uint8_t>(value));
}

void addQuestion(std::vector<std::uint8_t>& packet, std::string_view name)
{
    while (!name.empty()) {
        const std::size_t dot = std::min(name.find('.'), name.size());
        packet.push_back(static_cast<std::uint8_t>(dot));
        packet.insert(packet.end(), name.begin(), name.begin() + static_cast<std::ptrdiff_t>(dot));
        name.remove_prefix(std::min(dot + 1, name.size()));
    }
    packet.push_back(0);
    add16(packet, TypePtr);
    add16(packet, ClassInternet);
}

std::vector<std::uint8_t> header(std::size_t questions)
{
    std::vector<std::uint8_t> packet(HeaderSize, 0);
    packet[5] = static_cast<std::uint8_t>(questions);
    return packet;
}

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : _data(data), _size(size)
    {
    }

    bool read16(std::uint16_t& value)
    {
        if (_size - offset < 2) {
            return false;
        }
        value = static_cast<std::uint16_t>(_data[offset] << 8U | _data[offset + 1]);
        offset += 2;
        return true;
    }

    bool skip(std::size_t count)
    {
        if (_size - offset < count) {
            return false;
        }
        offset += count;
        return true;
    }

    // Names can continue at an earlier position of the packet.
    bool readName(Labels& labels)
    {
        labels.clear();
        std::size_t position = offset;
        int jumps            = 0;
        while (position < _size) {
            const std::uint8_t length = _data[position];
            if ((length & 0xC0U) == 0xC0U) {
                if (position + 1 >= _size || ++jumps > MaximumJumps) {
                    return false;
                }
                if (jumps == 1) {
                    offset = position + 2;
                }
                position = static_cast<std::size_t>(length & 0x3FU) << 8U | _data[position + 1];
                continue;
            }
            if ((length & 0xC0U) != 0) {
                return false;
            }
            if (length == 0) {
                if (jumps == 0) {
                    offset = position + 1;
                }
                return true;
            }
            if (position + 1 + length > _size || labels.size() >= MaximumRecords) {
                return false;
            }
            labels.emplace_back(reinterpret_cast<const char*>(_data + position + 1), length);
            position += 1U + length;
        }
        return false;
    }

    std::size_t offset = 0;

private:
    const std::uint8_t* _data;
    std::size_t _size;
};

bool sameText(std::string_view a, std::string_view b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

// Service of a name such as "Kitchen._airplay._tcp.local", with the labels before it.
const Service* serviceOf(const Labels& labels, std::size_t before)
{
    if (labels.size() != before + 3 || !sameText(labels.back(), "local")) {
        return nullptr;
    }
    const std::string type = labels[before] + "." + labels[before + 1];
    const auto service     = std::find_if(Services.begin(), Services.end(),
                                          [&type](const Service& other) { return sameText(other.type, type); });
    return service == Services.end() ? nullptr : &*service;
}

mdns::Description describe(std::string name, std::string_view kind, int rank)
{
    name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char letter) { return letter < 0x20; }),
               name.end());
    name.resize(std::min(name.size(), MaximumNameSize));
    return {name, std::string(kind), name.empty() ? 0 : rank};
}

std::size_t kindOrder(std::string_view kind)
{
    const auto service =
        std::find_if(Services.begin(), Services.end(), [kind](const Service& other) { return other.kind == kind; });
    return static_cast<std::size_t>(service - Services.begin());
}

}  // namespace

namespace mdns {

std::vector<std::uint8_t> serviceQuery()
{
    auto packet = header(Services.size());
    for (const auto& service : Services) {
        addQuestion(packet, std::string(service.type) + ".local");
    }
    return packet;
}

std::vector<std::uint8_t> addressQuery(const std::uint8_t (&address)[4])
{
    char name[32] = {};
    std::snprintf(name, sizeof(name), "%u.%u.%u.%u.in-addr.arpa", address[3], address[2], address[1], address[0]);
    auto packet = header(1);
    addQuestion(packet, name);
    return packet;
}

bool readAnswer(const std::uint8_t* data, std::size_t size, Description& description)
{
    description = {};
    if (size < HeaderSize || (data[2] & 0x80U) == 0) {
        return false;
    }
    Reader reader(data, size);
    std::array<std::uint16_t, 6> counts{};
    for (auto& count : counts) {
        reader.read16(count);
    }
    Labels name;
    for (std::size_t index = 0; index < counts[2]; ++index) {
        if (!reader.readName(name) || !reader.skip(4)) {
            return false;
        }
    }
    const std::size_t records =
        std::min<std::size_t>(static_cast<std::size_t>(counts[3]) + counts[4] + counts[5], MaximumRecords);
    for (std::size_t index = 0; index < records; ++index) {
        std::uint16_t type   = 0;
        std::uint16_t length = 0;
        if (!reader.readName(name) || !reader.read16(type) || !reader.skip(6) || !reader.read16(length)) {
            return false;
        }
        const std::size_t start = reader.offset;
        if (!reader.skip(length)) {
            return false;
        }
        if (type == TypeA && name.size() == 2 && sameText(name[1], "local")) {
            merge(description, describe(name[0], {}, HostRank));
        } else if (type == TypePtr) {
            Reader target(data, size);
            target.offset = start;
            Labels value;
            if (!target.readName(value)) {
                return false;
            }
            if (const Service* service = serviceOf(name, 0); service != nullptr) {
                const bool instance = service->readable && serviceOf(value, 1) == service;
                merge(description, describe(instance ? value[0] : "", service->kind, InstanceRank));
            } else if (!name.empty() && sameText(name.back(), "arpa") && !value.empty()) {
                merge(description, describe(value[0], {}, HostRank));
            }
        } else if (type == TypeTxt && serviceOf(name, 1) == &Services[0]) {
            // Cast devices keep the name chosen by the user in "fn".
            for (std::size_t position = start; position < start + length;) {
                const std::size_t count = data[position++];
                if (position + count > start + length) {
                    break;
                }
                const std::string_view text(reinterpret_cast<const char*>(data + position), count);
                if (text.substr(0, 3) == "fn=") {
                    merge(description, describe(std::string(text.substr(3)), Services[0].kind, FriendlyRank));
                }
                position += count;
            }
        }
    }
    return true;
}

void merge(Description& description, const Description& other)
{
    if (other.rank > description.rank) {
        description.name = other.name;
        description.rank = other.rank;
    }
    if (!other.kind.empty() && (description.kind.empty() || kindOrder(other.kind) < kindOrder(description.kind))) {
        description.kind = other.kind;
    }
}

}  // namespace mdns
