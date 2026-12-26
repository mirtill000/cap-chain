/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cstdio>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_random.h>
#include <utility>

namespace {

constexpr char Tag[]                  = "HAL-HTTP";
constexpr int TimeoutMs               = 10000;
constexpr std::size_t MaximumFormSize = 4096;
constexpr std::size_t ServerStackSize = 6144;
constexpr std::size_t ReadSize        = 1024;
constexpr int MaximumReceiveTimeouts  = 3;

httpd_handle_t server = nullptr;
// Not changed while the server runs.
std::string form_path;
std::string form_page;
Hal::WebFormHandler form_handler;

esp_err_t sendPage(httpd_req_t* request, const std::string& page)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(request, "Connection", "close");
    return httpd_resp_send(request, page.data(), static_cast<ssize_t>(page.size()));
}

esp_err_t onGet(httpd_req_t* request)
{
    return sendPage(request, form_page);
}

esp_err_t onPost(httpd_req_t* request)
{
    if (request->content_len > MaximumFormSize) {
        return httpd_resp_send_err(request, HTTPD_413_CONTENT_TOO_LARGE, "Too long");
    }
    std::string body(request->content_len, '\0');
    std::size_t received = 0;
    int timeouts         = 0;
    while (received < body.size()) {
        const int count = httpd_req_recv(request, body.data() + received, body.size() - received);
        if (count == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < MaximumReceiveTimeouts) {
            continue;
        }
        if (count <= 0) {
            return ESP_FAIL;
        }
        received += static_cast<std::size_t>(count);
    }
    return sendPage(request, form_handler(body));
}

}  // namespace

bool Hal::httpGet(const std::string& url, std::size_t maximumSize, std::string& body)
{
    body.clear();
    esp_http_client_config_t config = {};
    config.url                      = url.c_str();
    config.crt_bundle_attach        = esp_crt_bundle_attach;
    config.timeout_ms               = TimeoutMs;
    config.disable_auto_redirect    = true;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        return false;
    }

    bool success = false;
    // The address is not logged: it can tell where the user is.
    if (esp_http_client_open(client, 0) != ESP_OK || esp_http_client_fetch_headers(client) < 0) {
        ESP_LOGW(Tag, "no answer");
    } else if (const int status = esp_http_client_get_status_code(client); status != 200) {
        ESP_LOGW(Tag, "unexpected HTTP status %d", status);
    } else {
        std::string part(ReadSize, '\0');
        int count = 0;
        while ((count = esp_http_client_read(client, part.data(), static_cast<int>(part.size()))) > 0 &&
               body.size() + static_cast<std::size_t>(count) <= maximumSize) {
            body.append(part, 0, static_cast<std::size_t>(count));
        }
        success = count == 0 && esp_http_client_is_complete_data_received(client);
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return success;
}

std::string Hal::startWebForm(std::string page, WebFormHandler onSubmit)
{
    stopWebForm();
    const std::string address = getWifiStatus().ipAddress;
    if (!isWifiConnected() || address.empty()) {
        return {};
    }

    char path[18] = {};
    std::snprintf(path, sizeof(path), "/%08lx%08lx", static_cast<unsigned long>(esp_random()),
                  static_cast<unsigned long>(esp_random()));
    form_path    = path;
    form_page    = std::move(page);
    form_handler = std::move(onSubmit);

    httpd_config_t config   = HTTPD_DEFAULT_CONFIG();
    config.stack_size       = ServerStackSize;
    config.max_open_sockets = 3;
    config.lru_purge_enable = true;
    if (httpd_start(&server, &config) != ESP_OK) {
        server = nullptr;
        ESP_LOGE(Tag, "cannot start the server");
        return {};
    }
    httpd_uri_t get  = {};
    get.uri          = form_path.c_str();
    get.method       = HTTP_GET;
    get.handler      = onGet;
    httpd_uri_t post = get;
    post.method      = HTTP_POST;
    post.handler     = onPost;
    if (httpd_register_uri_handler(server, &get) != ESP_OK || httpd_register_uri_handler(server, &post) != ESP_OK) {
        stopWebForm();
        return {};
    }
    return "http://" + address + form_path;
}

void Hal::stopWebForm()
{
    if (server != nullptr) {
        // Waits for the request being served.
        httpd_stop(server);
        server = nullptr;
    }
    form_page.clear();
    form_handler = nullptr;
}
