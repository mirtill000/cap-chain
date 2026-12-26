/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>

namespace lan_ports {

struct Port {
    std::uint16_t number = 0;
    const char* service  = "";
};

// Services that are common at home, in order. The names tell what usually answers, not what was found.
inline constexpr std::array<Port, 28> Ports = {{
    {21, "FTP files"},        {22, "SSH"},
    {23, "Telnet, not safe"}, {53, "DNS"},
    {80, "Web page"},         {139, "Windows files"},
    {443, "Secure web page"}, {445, "Windows files"},
    {515, "Printer"},         {548, "Apple files"},
    {554, "Camera video"},    {631, "Printer"},
    {1883, "MQTT"},           {3306, "MySQL"},
    {3389, "Remote desktop"}, {5000, "Web service"},
    {5432, "PostgreSQL"},     {5900, "Remote screen"},
    {7000, "AirPlay"},        {8008, "Cast"},
    {8009, "Cast"},           {8080, "Web page"},
    {8123, "Home Assistant"}, {8443, "Secure web page"},
    {8883, "Secure MQTT"},    {9100, "Printer"},
    {32400, "Plex"},          {62078, "Apple device"},
}};

}  // namespace lan_ports
