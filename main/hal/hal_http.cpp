/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_http_server.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <utility>

namespace {

constexpr char Tag[]    = "HAL-HTTP";
constexpr int TimeoutMs = 10000;
// The answer is written after the question has arrived.
constexpr int PostTimeoutMs           = 25000;
constexpr std::size_t MaximumFormSize = 4096;
constexpr std::size_t ServerStackSize = 8192;
constexpr std::size_t ReadSize        = 1024;
constexpr std::size_t UploadSize      = 4096;
constexpr int ReceiveTimeoutS         = 2;
constexpr int MaximumReceiveTimeouts  = 5;

httpd_handle_t server = nullptr;
std::atomic<bool> stopping{false};
// Not changed while the server runs.
std::string site_path;
std::size_t maximum_upload = 0;
Hal::WebHandler site_handler;

std::string headerOf(httpd_req_t* request, const char* name)
{
    std::string value(httpd_req_get_hdr_value_len(request, name), '\0');
    if (value.empty() || value.size() > 200 ||
        httpd_req_get_hdr_value_str(request, name, value.data(), value.size() + 1) != ESP_OK) {
        return {};
    }
    return value;
}

esp_err_t onRequest(httpd_req_t* request)
{
    WebRequest received;
    received.post = request->method == HTTP_POST;
    received.path = std::string(request->uri).substr(site_path.size());
    if (received.post) {
        if (request->content_len > maximum_upload) {
            return httpd_resp_send_err(request, HTTPD_413_CONTENT_TOO_LARGE, "Too long");
        }
        received.contentType = headerOf(request, "Content-Type");
        auto& body           = received.body;
        body.resize(request->content_len);
        std::size_t count = 0;
        int timeouts      = 0;
        while (count < body.size()) {
            const int part = httpd_req_recv(request, body.data() + count, body.size() - count);
            if (stopping || (part == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts >= MaximumReceiveTimeouts)) {
                return ESP_FAIL;
            }
            if (part == HTTPD_SOCK_ERR_TIMEOUT) {
                continue;
            }
            if (part <= 0) {
                return ESP_FAIL;
            }
            timeouts = 0;
            count += static_cast<std::size_t>(part);
        }
    }

    const WebReply reply = site_handler(received);
    if (!reply.found) {
        return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "Not found");
    }
    httpd_resp_set_type(request, reply.type.c_str());
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(request, "Connection", "close");
    const std::string disposition = "attachment; filename=\"" + reply.fileName + "\"";
    if (!reply.fileName.empty()) {
        httpd_resp_set_hdr(request, "Content-Disposition", disposition.c_str());
    }
    return httpd_resp_send(request, reply.body.data(), static_cast<ssize_t>(reply.body.size()));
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

int Hal::httpPost(const HttpPost& request, std::size_t maximumSize, std::string& answer,
                  const std::atomic<bool>& cancelled)
{
    answer.clear();
    esp_http_client_config_t config = {};
    config.url                      = request.url.c_str();
    config.method                   = HTTP_METHOD_POST;
    config.crt_bundle_attach        = esp_crt_bundle_attach;
    config.timeout_ms               = PostTimeoutMs;
    config.disable_auto_redirect    = true;
    // Room for the longest header.
    config.buffer_size_tx           = 1024;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        return 0;
    }
    for (const auto& [name, value] : request.headers) {
        esp_http_client_set_header(client, name.c_str(), value.c_str());
    }

    const std::int64_t started = esp_timer_get_time();
    bool success               = esp_http_client_open(client, static_cast<int>(request.size)) == ESP_OK;
    const std::int64_t opened  = esp_timer_get_time();
    std::string part;
    std::size_t sent = 0;
    while (success && !cancelled && request.body(part)) {
        for (std::size_t written = 0; success && written < part.size();) {
            const int result =
                esp_http_client_write(client, part.data() + written, static_cast<int>(part.size() - written));
            success = result > 0;
            written += success ? static_cast<std::size_t>(result) : 0;
        }
        sent += part.size();
    }
    const std::int64_t finished = esp_timer_get_time();
    success                     = success && !cancelled && sent == request.size;
    int status                  = 0;
    if (success && esp_http_client_fetch_headers(client) >= 0) {
        part.assign(ReadSize, '\0');
        int count = 0;
        while (!cancelled && (count = esp_http_client_read(client, part.data(), static_cast<int>(part.size()))) > 0 &&
               answer.size() + static_cast<std::size_t>(count) <= maximumSize) {
            answer.append(part, 0, static_cast<std::size_t>(count));
        }
        if (count == 0 && !cancelled && esp_http_client_is_complete_data_received(client)) {
            status = esp_http_client_get_status_code(client);
        }
    }
    const std::int64_t answered = esp_timer_get_time();
    ESP_LOGI(Tag, "POST: status %d, %u bytes, connected in %d ms, sent in %d ms, answered in %d ms, heap %u", status,
             static_cast<unsigned>(sent), static_cast<int>((opened - started) / 1000),
             static_cast<int>((finished - opened) / 1000), static_cast<int>((answered - finished) / 1000),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return status;
}

bool Hal::httpUpload(const std::string& url, const std::string& path, const std::string& name,
                     std::atomic<int>& progress, const std::atomic<bool>& cancelled)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::rewind(file);

    esp_http_client_config_t config = {};
    config.url                      = url.c_str();
    config.method                   = HTTP_METHOD_POST;
    config.timeout_ms               = TimeoutMs;
    config.disable_auto_redirect    = true;
    esp_http_client_handle_t client = size > 0 ? esp_http_client_init(&config) : nullptr;
    bool success                    = false;
    if (client != nullptr) {
        const std::string disposition = "attachment; filename=\"" + name + "\"";
        esp_http_client_set_header(client, "Content-Type", "audio/wav");
        esp_http_client_set_header(client, "Content-Disposition", disposition.c_str());
        success = esp_http_client_open(client, static_cast<int>(size)) == ESP_OK;
        std::string part(UploadSize, '\0');
        long sent = 0;
        while (success && sent < size && !cancelled) {
            const std::size_t count = std::fread(part.data(), 1, part.size(), file);
            std::size_t written     = 0;
            while (success && written < count) {
                const int result =
                    esp_http_client_write(client, part.data() + written, static_cast<int>(count - written));
                success = result > 0;
                written += success ? static_cast<std::size_t>(result) : 0;
            }
            success = success && count > 0;
            sent += static_cast<long>(count);
            progress = static_cast<int>(static_cast<std::int64_t>(sent) * 100 / size);
        }
        success          = success && sent == size && esp_http_client_fetch_headers(client) >= 0;
        const int status = success ? esp_http_client_get_status_code(client) : 0;
        success          = status >= 200 && status < 300;
        if (!success) {
            ESP_LOGW(Tag, "upload failed, HTTP status %d", status);
        }
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
    }
    std::fclose(file);
    return success;
}

std::string Hal::startWebSite(std::size_t maximumUpload, WebHandler handler)
{
    stopWebForm();
    const std::string address = getWifiStatus().ipAddress;
    if (!isWifiConnected() || address.empty()) {
        return {};
    }

    char path[18] = {};
    std::snprintf(path, sizeof(path), "/%08lx%08lx", static_cast<unsigned long>(esp_random()),
                  static_cast<unsigned long>(esp_random()));
    site_path      = path;
    maximum_upload = maximumUpload;
    site_handler   = std::move(handler);
    stopping       = false;

    httpd_config_t config    = HTTPD_DEFAULT_CONFIG();
    config.stack_size        = ServerStackSize;
    config.max_open_sockets  = 3;
    config.lru_purge_enable  = true;
    config.recv_wait_timeout = ReceiveTimeoutS;
    config.uri_match_fn      = httpd_uri_match_wildcard;
    if (httpd_start(&server, &config) != ESP_OK) {
        server = nullptr;
        ESP_LOGE(Tag, "cannot start the server");
        return {};
    }
    const std::string pattern = site_path + "*";
    httpd_uri_t get           = {};
    get.uri                   = pattern.c_str();
    get.method                = HTTP_GET;
    get.handler               = onRequest;
    httpd_uri_t post          = get;
    post.method               = HTTP_POST;
    if (httpd_register_uri_handler(server, &get) != ESP_OK || httpd_register_uri_handler(server, &post) != ESP_OK) {
        stopWebForm();
        return {};
    }
    return "http://" + address + site_path;
}

std::string Hal::startWebForm(std::string page, WebFormHandler onSubmit)
{
    return startWebSite(MaximumFormSize,
                        [page = std::move(page), submit = std::move(onSubmit)](const WebRequest& request) {
                            WebReply reply;
                            reply.found = request.path.empty();
                            if (reply.found) {
                                reply.body = request.post ? submit(request.body) : page;
                            }
                            return reply;
                        });
}

void Hal::stopWebForm()
{
    stopping = true;
    if (server != nullptr) {
        // Waits for the request being served.
        httpd_stop(server);
        server = nullptr;
    }
    site_handler = nullptr;
}
