/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <string_view>
#include <thread>

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

// Invented answers. CHAIN_CAPTAIN_SIMU_HTTP=failed never answers. CHAIN_CAPTAIN_SIMU_FORM is
// submitted as soon as the form is served.
// CHAIN_CAPTAIN_SIMU_IRDB is a folder with the infrared files of the Unleashed firmware.
// CHAIN_CAPTAIN_SIMU_POST is a file with the answer to httpPost(), or a status such as 503. Without it nothing answers.
// CHAIN_CAPTAIN_SIMU_POST_BODY is a file where the sent body is written, without the headers.
// CHAIN_CAPTAIN_SIMU_UPLOAD is a file sent to a site that accepts uploads.

namespace {

constexpr std::string_view Places = R"({"results":[
{"name":"Riverton","latitude":10.5,"longitude":20.25,"country":"Example Land","admin1":"North"},
{"name":"R\u00edverton Alta","latitude":-10.5,"longitude":21.0,"country":"Example Land","admin1":"South"},
{"name":"Riverton","latitude":11.0,"longitude":-22.0,"country":"Sample Isles"}]})";

constexpr std::string_view Forecast = R"({"utc_offset_seconds":3600,
"current":{"time":"2026-05-14T10:15","temperature_2m":18.6,"weather_code":2,"wind_speed_10m":11.2,"is_day":1},
"daily":{"time":["2026-05-14","2026-05-15","2026-05-16"],"weather_code":[2,61,95],
"temperature_2m_max":[21.4,17.2,15.0],"temperature_2m_min":[11.8,10.1,-0.4]}})";

std::string variable(const char* name)
{
    const char* value = std::getenv(name);
    return value == nullptr ? "" : value;
}

// The dates of the answer above become those of today.
std::string forecastNow()
{
    std::string text(Forecast);
    const std::time_t now = std::time(nullptr);
    for (int day = 0; day < 3; ++day) {
        const std::time_t time = now + day * 24 * 60 * 60;
        std::tm value{};
        localtime_r(&time, &value);
        char date[32] = {};
        char old[16]  = {};
        std::snprintf(old, sizeof(old), "2026-05-%d", 14 + day);
        if (day == 0) {
            std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M", &value);
            const std::string moment = std::string(old) + "T10:15";
            text.replace(text.find(moment), moment.size(), date);
        }
        std::strftime(date, sizeof(date), "%Y-%m-%d", &value);
        text.replace(text.find(old), std::strlen(old), date);
    }
    return text;
}

}  // namespace

bool Hal::httpGet(const std::string& url, std::size_t maximumSize, std::string& body)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    body.clear();
    if (variable("CHAIN_CAPTAIN_SIMU_HTTP") == "failed") {
        return false;
    }
    if (url.find("/infrared/assets/") != std::string::npos) {
        std::ifstream file(variable("CHAIN_CAPTAIN_SIMU_IRDB") + url.substr(url.rfind('/')), std::ios::binary);
        body.assign(std::istreambuf_iterator<char>(file), {});
        return !body.empty() && body.size() <= maximumSize;
    }
    body = url.find("geocoding") != std::string::npos ? std::string(Places) : forecastNow();
    // Weather code to draw instead of the first one.
    const std::string code = variable("CHAIN_CAPTAIN_SIMU_WEATHER_CODE");
    if (const auto position = body.find("\"weather_code\":2"); !code.empty() && position != std::string::npos) {
        body.replace(position + 15, 1, code);
    }
    return body.size() <= maximumSize;
}

int Hal::httpPost(const HttpPost& request, std::size_t maximumSize, std::string& answer,
                  const std::atomic<bool>& cancelled)
{
    answer.clear();
    std::string body;
    std::string part;
    while (!cancelled && request.body(part)) {
        body += part;
    }
    const std::string copy = variable("CHAIN_CAPTAIN_SIMU_POST_BODY");
    if (!copy.empty()) {
        std::ofstream(copy, std::ios::binary) << body;
    }
    for (int wait = 0; wait < 15 && !cancelled; ++wait) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    const std::string source = variable("CHAIN_CAPTAIN_SIMU_POST");
    if (cancelled || source.empty() || body.size() != request.size) {
        return 0;
    }
    if (source.find_first_not_of("0123456789") == std::string::npos) {
        return std::atoi(source.c_str());
    }
    std::ifstream file(source, std::ios::binary);
    answer.assign(std::istreambuf_iterator<char>(file), {});
    return answer.empty() || answer.size() > maximumSize ? 0 : 200;
}

// Really sends the file, to try a receiver on this computer.
bool Hal::httpUpload(const std::string& url, const std::string& path, const std::string& name,
                     std::atomic<int>& progress, const std::atomic<bool>& cancelled)
{
#ifdef _WIN32
    (void)url;
    (void)path;
    (void)name;
    (void)progress;
    (void)cancelled;
    return false;
#else
    const std::size_t slash   = url.find('/', 7);
    const std::string host    = url.substr(7, slash - 7);
    const std::size_t colon   = host.find(':');
    const std::string target  = slash == std::string::npos ? "/" : url.substr(slash);
    sockaddr_in address       = {};
    address.sin_family        = AF_INET;
    const std::string port    = colon == std::string::npos ? "80" : host.substr(colon + 1);
    address.sin_port          = htons(static_cast<std::uint16_t>(std::atoi(port.c_str())));
    const std::string numbers = host.substr(0, colon);
    if (variable("CHAIN_CAPTAIN_SIMU_HTTP") == "failed" ||
        inet_pton(AF_INET, numbers.c_str(), &address.sin_addr) != 1) {
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    const std::string body((std::istreambuf_iterator<char>(file)), {});
    const int connection = socket(AF_INET, SOCK_STREAM, 0);
    std::string request  = "POST " + target + " HTTP/1.1\r\nHost: " + host +
                          "\r\nContent-Type: audio/wav\r\nContent-Disposition: attachment; filename=\"" + name +
                          "\"\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" +
                          body;
    bool success =
        !body.empty() && connect(connection, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0;
    for (std::size_t sent = 0; success && sent < request.size() && !cancelled;) {
        const ssize_t count =
            send(connection, request.data() + sent, std::min<std::size_t>(request.size() - sent, 4096), MSG_NOSIGNAL);
        success = count > 0;
        sent += success ? static_cast<std::size_t>(count) : 0;
        progress = static_cast<int>(sent * 100 / request.size());
    }
    char answer[13] = {};
    success         = success && recv(connection, answer, 12, MSG_WAITALL) == 12 && answer[9] == '2';
    ::close(connection);
    return success;
#endif
}

std::string Hal::startWebSite(std::size_t maximumUpload, WebHandler handler)
{
    const std::string path = variable("CHAIN_CAPTAIN_SIMU_UPLOAD");
    if (!path.empty()) {
        std::ifstream file(path, std::ios::binary);
        WebRequest request;
        request.post        = true;
        request.contentType = "multipart/form-data; boundary=simu";
        request.body = "--simu\r\nContent-Disposition: form-data; name=\"file\"; filename=\"Upload_Test.ir\"\r\n\r\n";
        request.body.append(std::istreambuf_iterator<char>(file), {});
        request.body += "\r\n--simu--\r\n";
        if (request.body.size() <= maximumUpload) {
            handler(request);
        }
    }
    return "http://192.0.2.10/0123456789abcdef";
}

std::string Hal::startWebForm(std::string page, WebFormHandler onSubmit)
{
    (void)page;
    const std::string body = variable("CHAIN_CAPTAIN_SIMU_FORM");
    if (!body.empty()) {
        onSubmit(body);
    }
    return "http://192.0.2.10/0123456789abcdef";
}

void Hal::stopWebForm()
{
}
