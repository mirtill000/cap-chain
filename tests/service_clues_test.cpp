/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_lan_ports/port_names.h>
#include <apps/app_lan_ports/service_clues.h>
#include <random>

using namespace lan_ports;
using Ask = ServiceQuestion;

namespace {

std::string nameOf(Ask question, const std::string& text, std::uint16_t port = 1, const std::string& certificate = "")
{
    return readService({port, question, text, certificate}).name;
}

const std::string Description =
    "HTTP/1.1 200 OK\r\nSERVER: Linux UPnP/1.0\r\nLOCATION: http://192.0.2.1:80/d.xml\r\n\r\nHTTP/1.0 200 OK\r\n\r\n"
    "<root><device><deviceType>urn:schemas-upnp-org:device:MediaRenderer:1</deviceType><friendlyName>Salotto &amp; "
    "cucina</friendlyName><manufacturer>Acme</manufacturer><modelName>Acme One</modelName></device></root>";

void testServices()
{
    CHECK(nameOf(Ask::Listen, "SSH-2.0-OpenSSH_9.2p1 Debian-2\r\n") == "OpenSSH 9.2p1 Debian-2");
    CHECK(nameOf(Ask::Listen, "SSH-2.0-dropbear\r\n") == "dropbear");
    CHECK(nameOf(Ask::Listen, "SSH-") == "SSH-");
    CHECK(nameOf(Ask::Listen, "220 ProFTPD Server ready\r\n") == "ProFTPD Server ready");
    CHECK(nameOf(Ask::Listen, "RFB 003.008\n") == "VNC 3.8");
    CHECK(nameOf(Ask::Listen, "* OK IMAP ready\r\n") == "IMAP ready");
    CHECK(nameOf(Ask::Listen, std::string("\x4a\0\0\0\x0a", 5) + "8.0.36" + std::string(1, '\0') + "abc") ==
          "MySQL 8.0.36");
    CHECK(nameOf(Ask::Listen, "\xff\xfd\x18\xff\xfb\x01\r\nrouter login: ", 23) == "router login:");
    CHECK(nameOf(Ask::Listen, "").empty());
    CHECK(nameOf(Ask::Web, "HTTP/1.1 200 OK\r\nServer: nginx/1.24\r\n\r\n<TITLE>\n My &quot;NAS&quot;\n</TITLE>") ==
          "My \"NAS\"");
    CHECK(nameOf(Ask::Web, "HTTP/1.1 200 OK\r\nserver:nginx/1.24\r\n\r\nServer: other") == "nginx/1.24");
    CHECK(nameOf(Ask::Web, "HTTP/1.1 200 OK\r\n\r\nServer: other").empty());
    CHECK(nameOf(Ask::Web, "HTTP/1.1 401 No\r\nWWW-Authenticate: Basic realm=\"TP-LINK\"\r\nServer: x\r\n\r\n") ==
          "TP-LINK");
    CHECK(nameOf(Ask::Web, "HTTP/1.1 200 OK\r\n\r\n<title>never closed").empty());
    CHECK(nameOf(Ask::SecureWeb, "", 443, "C=TW, O=Synology Inc., CN=synology") == "synology");
    CHECK(nameOf(Ask::Upnp, Description) == "Salotto & cucina");
    const auto service = readService({80, Ask::Web, "HTTP/1.1 302 Found\r\nLocation: /login\r\n\r\n", ""});
    CHECK(service.details == "Goes to: /login\nAnswer: HTTP/1.1 302 Found");
}

void testIdentity()
{
    CHECK(identify({}, {}, false).kind.empty());
    CHECK(identify({80, 9100}, {}, false).kind == "Printer");
    CHECK(identify({80, 9100}, {}, true).kind == "Router");
    CHECK(identify({22}, {{22, Ask::Listen, "SSH-2.0-OpenSSH_9 Ubuntu-3", ""}}, false).kind == "Ubuntu computer");
    const auto speaker = identify({}, {{1900, Ask::Upnp, Description, ""}}, false);
    CHECK(speaker.kind == "TV or speaker" && speaker.model == "Acme One");
    const auto storage = identify({443}, {{443, Ask::SecureWeb, "", "O=Synology Inc., CN=synology"}}, false);
    CHECK(storage.kind == "File storage" && storage.model == "Synology" && storage.reason == "the answer of port 443");
    // A server for the house on the router does not change its model.
    const auto router = identify({}, {{80, Ask::Web, "Pi-hole", ""}}, true);
    CHECK(router.kind == "Router" && router.model.empty());
}

void testAnything()
{
    std::mt19937 random(7);
    const std::string pieces[] = {"<title",      ">",    "</",     "\r\n",  "Server:", "realm=\"", "\xff",
                                  "&amp;&amp;",  "SSH-", "HTTP/",  "RFB ",  "220 ",    "\xc3",     std::string(1, '\0'),
                                  "<modelName>", " ",    "CN=, O", "* OK ", "-",       "\n",       "x"};
    for (int round = 0; round < 20000; ++round) {
        std::string text;
        for (unsigned count = random() % 12; count > 0; --count) {
            text += pieces[random() % std::size(pieces)];
        }
        const auto question = static_cast<Ask>(random() % 6);
        const ServiceAnswer answer{static_cast<std::uint16_t>(random() % 2 == 0 ? 23 : 80), question, text, text};
        const auto service = readService(answer);
        CHECK(service.name.size() <= 110);
        identify({80}, {answer}, false);
    }
}

void testPorts()
{
    for (std::size_t index = 1; index < Ports.size(); ++index) {
        CHECK(Ports[index - 1].number < Ports[index].number);
    }
    // They could print it.
    CHECK(findPort(9100)->question == Ask::None && findPort(515)->question == Ask::None);
    CHECK(findPort(4) == nullptr);
}

}  // namespace

int main()
{
    testServices();
    testIdentity();
    testAnything();
    testPorts();
    return finish();
}
