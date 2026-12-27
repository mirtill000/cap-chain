/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <hal/service_question.h>

namespace lan_ports {

struct Port {
    std::uint16_t number     = 0;
    const char* service      = "";
    ServiceQuestion question = ServiceQuestion::None;
};

using Ask = ServiceQuestion;

// Services that are common at home, in order. The names tell what usually answers, not what was found. Printers are
// never asked on their ports: some print whatever they receive.
inline constexpr std::array<Port, 48> Ports = {{
    {21, "FTP files", Ask::Listen},
    {22, "SSH", Ask::Listen},
    {23, "Telnet, not safe", Ask::Listen},
    {25, "Mail", Ask::Listen},
    {53, "DNS", Ask::None},
    {80, "Web page", Ask::Web},
    {81, "Web page", Ask::Web},
    {110, "Mail", Ask::Listen},
    {111, "Unix services", Ask::None},
    {135, "Windows services", Ask::None},
    {139, "Windows files", Ask::None},
    {143, "Mail", Ask::Listen},
    {389, "Directory", Ask::None},
    {443, "Secure web page", Ask::SecureWeb},
    {445, "Windows files", Ask::None},
    {515, "Printer", Ask::None},
    {548, "Apple files", Ask::None},
    {554, "Camera video", Ask::Rtsp},
    {631, "Printer", Ask::Web},
    {873, "Rsync files", Ask::Listen},
    {993, "Secure mail", Ask::None},
    {1400, "Sonos", Ask::Web},
    {1883, "MQTT", Ask::None},
    {2049, "Unix files", Ask::None},
    {3306, "MySQL", Ask::Listen},
    {3389, "Remote desktop", Ask::None},
    {5000, "Web service", Ask::Web},
    {5001, "Secure web service", Ask::SecureWeb},
    {5357, "Windows devices", Ask::Web},
    {5432, "PostgreSQL", Ask::None},
    {5900, "Remote screen", Ask::Listen},
    {6379, "Redis", Ask::None},
    {7000, "AirPlay", Ask::Web},
    {8000, "Web page", Ask::Web},
    {8006, "Proxmox", Ask::SecureWeb},
    {8008, "Cast", Ask::Web},
    {8009, "Cast", Ask::None},
    {8080, "Web page", Ask::Web},
    {8081, "Web page", Ask::Web},
    {8123, "Home Assistant", Ask::Web},
    {8443, "Secure web page", Ask::SecureWeb},
    {8883, "Secure MQTT", Ask::None},
    {8888, "Web page", Ask::Web},
    {9000, "Web service", Ask::Web},
    {9090, "Web service", Ask::Web},
    {9100, "Printer", Ask::None},
    {32400, "Plex", Ask::Web},
    {62078, "Apple device", Ask::None},
}};

inline const Port* findPort(std::uint16_t number)
{
    for (const auto& port : Ports) {
        if (port.number == number) {
            return &port;
        }
    }
    return nullptr;
}

}  // namespace lan_ports
