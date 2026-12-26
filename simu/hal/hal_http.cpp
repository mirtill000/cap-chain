/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string_view>
#include <thread>

// Invented answers. CHAIN_CAPTAIN_SIMU_HTTP=failed never answers. CHAIN_CAPTAIN_SIMU_FORM is
// submitted as soon as the form is served.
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

}  // namespace

bool Hal::httpGet(const std::string& url, std::size_t maximumSize, std::string& body)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    body.clear();
    if (variable("CHAIN_CAPTAIN_SIMU_HTTP") == "failed") {
        return false;
    }
    body = std::string(url.find("geocoding") != std::string::npos ? Places : Forecast);
    // Weather code to draw instead of the first one.
    const std::string code = variable("CHAIN_CAPTAIN_SIMU_WEATHER_CODE");
    if (const auto position = body.find("\"weather_code\":2"); !code.empty() && position != std::string::npos) {
        body.replace(position + 15, 1, code);
    }
    return body.size() <= maximumSize;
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
