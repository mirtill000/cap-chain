/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ota_receiver.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mbedtls/pk.h>
#include <memory>

namespace hal::internal {

namespace {

constexpr char Tag[]                = "HAL-OTA";
constexpr char Magic[]              = {'C', 'A', 'P', 'O', 'T', 'A', '0', '1'};
constexpr std::size_t SignedSize    = 64;
constexpr std::size_t SignatureRoom = OtaHeaderSize - SignedSize - 2;
constexpr std::size_t ChunkSize     = 4096;
constexpr int MaximumRedirects      = 5;
constexpr int TimeoutMs             = 10000;

std::uint32_t readU32(const std::uint8_t* data)
{
    return data[0] | (data[1] << 8U) | (data[2] << 16U) | (static_cast<std::uint32_t>(data[3]) << 24U);
}

class Download {
public:
    explicit Download(const std::atomic<bool>& cancelled) : _cancelled(cancelled)
    {
    }

    ~Download()
    {
        if (_client != nullptr) {
            esp_http_client_close(_client);
            esp_http_client_cleanup(_client);
        }
    }

    OtaResult open(const char* url)
    {
        esp_http_client_config_t config = {};
        config.url                      = url;
        config.crt_bundle_attach        = esp_crt_bundle_attach;
        config.timeout_ms               = TimeoutMs;
        // GitHub redirects to signed URLs of more than 1 KB.
        config.buffer_size    = ChunkSize;
        config.buffer_size_tx = ChunkSize;
        _client               = esp_http_client_init(&config);
        if (_client == nullptr) {
            return OtaResult::Network;
        }

        for (int hop = 0; hop <= MaximumRedirects; ++hop) {
            if (_cancelled) {
                return OtaResult::Cancelled;
            }
            if (esp_http_client_open(_client, 0) != ESP_OK || esp_http_client_fetch_headers(_client) < 0) {
                return OtaResult::Network;
            }
            const int status = esp_http_client_get_status_code(_client);
            if (status == 200) {
                return OtaResult::Ok;
            }
            if (status == 404) {
                return OtaResult::NotFound;
            }
            if (status < 300 || status >= 400 || esp_http_client_set_redirection(_client) != ESP_OK) {
                ESP_LOGW(Tag, "unexpected HTTP status %d", status);
                return OtaResult::Network;
            }
            esp_http_client_close(_client);
        }
        return OtaResult::Network;
    }

    OtaResult read(std::uint8_t* data, std::size_t size)
    {
        std::size_t received = 0;
        while (received < size) {
            if (_cancelled) {
                return OtaResult::Cancelled;
            }
            const int count = esp_http_client_read(_client, reinterpret_cast<char*>(data + received),
                                                   static_cast<int>(size - received));
            if (count <= 0) {
                return OtaResult::Network;
            }
            received += static_cast<std::size_t>(count);
        }
        return OtaResult::Ok;
    }

private:
    const std::atomic<bool>& _cancelled;
    esp_http_client_handle_t _client = nullptr;
};

OtaResult openPackage(Download& download, const char* url, const char* publicKeyPem, OtaPackageInfo& info)
{
    OtaResult result = download.open(url);
    if (result != OtaResult::Ok) {
        return result;
    }
    std::uint8_t header[OtaHeaderSize] = {};
    result                             = download.read(header, sizeof(header));
    if (result != OtaResult::Ok) {
        return result;
    }
    return verifyOtaHeader(header, publicKeyPem, info) ? OtaResult::Ok : OtaResult::Signature;
}

}  // namespace

std::uint32_t parseOtaVersion(const char* text)
{
    unsigned major = 0;
    unsigned minor = 0;
    unsigned patch = 0;
    if (std::sscanf(text, "%u.%u.%u", &major, &minor, &patch) != 3 || major > 0xFFFF || minor > 0xFF || patch > 0xFF) {
        return 0;
    }
    return major << 16U | minor << 8U | patch;
}

std::string formatOtaVersion(std::uint32_t version)
{
    char text[24] = {};
    std::snprintf(text, sizeof(text), "%u.%u.%u", static_cast<unsigned>(version >> 16U),
                  static_cast<unsigned>((version >> 8U) & 0xFFU), static_cast<unsigned>(version & 0xFFU));
    return text;
}

bool verifyOtaHeader(const std::uint8_t (&header)[OtaHeaderSize], const char* publicKeyPem, OtaPackageInfo& info)
{
    const std::size_t signatureSize = header[SignedSize] | (header[SignedSize + 1] << 8U);
    if (std::memcmp(header, Magic, sizeof(Magic)) != 0 || signatureSize == 0 || signatureSize > SignatureRoom) {
        return false;
    }

    std::uint8_t digest[32] = {};
    if (mbedtls_sha256(header, SignedSize, digest, 0) != 0) {
        return false;
    }
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const bool valid =
        mbedtls_pk_parse_public_key(&key, reinterpret_cast<const unsigned char*>(publicKeyPem),
                                    std::strlen(publicKeyPem) + 1) == 0 &&
        mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), header + SignedSize + 2, signatureSize) == 0;
    mbedtls_pk_free(&key);
    if (!valid) {
        ESP_LOGW(Tag, "rejected a package with an invalid signature");
        return false;
    }

    info.version   = readU32(header + 8);
    info.imageSize = readU32(header + 12);
    std::memcpy(info.sha256, header + 16, sizeof(info.sha256));
    return info.version != 0 && info.imageSize != 0;
}

OtaReceiver::OtaReceiver()
{
    mbedtls_sha256_init(&_sha);
}

OtaReceiver::~OtaReceiver()
{
    if (_open) {
        esp_ota_abort(_handle);
    }
    mbedtls_sha256_free(&_sha);
}

OtaResult OtaReceiver::begin(const OtaPackageInfo& info)
{
    _info      = info;
    _received  = 0;
    _partition = esp_ota_get_next_update_partition(nullptr);
    if (_partition == nullptr || info.imageSize > _partition->size || mbedtls_sha256_starts(&_sha, 0) != 0) {
        return OtaResult::Flash;
    }
    const esp_err_t result = esp_ota_begin(_partition, OTA_WITH_SEQUENTIAL_WRITES, &_handle);
    if (result != ESP_OK) {
        ESP_LOGE(Tag, "cannot start the update: %s", esp_err_to_name(result));
        return OtaResult::Flash;
    }
    _open = true;
    return OtaResult::Ok;
}

OtaResult OtaReceiver::write(const std::uint8_t* data, std::size_t size)
{
    if (!_open || size > _info.imageSize - _received || mbedtls_sha256_update(&_sha, data, size) != 0 ||
        esp_ota_write(_handle, data, size) != ESP_OK) {
        return OtaResult::Flash;
    }
    _received += size;
    return OtaResult::Ok;
}

OtaResult OtaReceiver::finish()
{
    std::uint8_t digest[32] = {};
    if (!_open || _received != _info.imageSize || mbedtls_sha256_finish(&_sha, digest) != 0) {
        return OtaResult::Flash;
    }
    if (std::memcmp(digest, _info.sha256, sizeof(digest)) != 0) {
        ESP_LOGW(Tag, "the image does not match its signed hash");
        return OtaResult::Signature;
    }

    _open = false;
    esp_app_desc_t description;
    if (esp_ota_end(_handle) != ESP_OK || esp_ota_get_partition_description(_partition, &description) != ESP_OK ||
        std::strcmp(description.project_name, esp_app_get_description()->project_name) != 0 ||
        parseOtaVersion(description.version) != _info.version || esp_ota_set_boot_partition(_partition) != ESP_OK) {
        return OtaResult::Flash;
    }
    return OtaResult::Ok;
}

OtaResult fetchOtaInfo(const char* url, const char* publicKeyPem, const std::atomic<bool>& cancelled,
                       OtaPackageInfo& info)
{
    Download download(cancelled);
    return openPackage(download, url, publicKeyPem, info);
}

OtaResult installOta(const char* url, const char* publicKeyPem, const std::atomic<bool>& cancelled,
                     const OtaPackageInfo& expected, const std::function<void(int percent)>& onProgress)
{
    Download download(cancelled);
    OtaPackageInfo info;
    OtaResult result = openPackage(download, url, publicKeyPem, info);
    if (result != OtaResult::Ok) {
        return result;
    }
    if (info.version != expected.version || std::memcmp(info.sha256, expected.sha256, sizeof(info.sha256)) != 0) {
        // A new release was published between the check and the installation.
        return OtaResult::Network;
    }

    OtaReceiver receiver;
    result = receiver.begin(info);
    std::unique_ptr<std::uint8_t[]> buffer(new (std::nothrow) std::uint8_t[ChunkSize]);
    if (!buffer) {
        return OtaResult::Flash;
    }
    std::uint32_t received = 0;
    while (result == OtaResult::Ok && received < info.imageSize) {
        const std::size_t size = std::min<std::size_t>(ChunkSize, info.imageSize - received);
        result                 = download.read(buffer.get(), size);
        if (result == OtaResult::Ok) {
            result = receiver.write(buffer.get(), size);
        }
        received += size;
        if (onProgress) {
            onProgress(static_cast<int>(static_cast<std::uint64_t>(received) * 100U / info.imageSize));
        }
        vTaskDelay(1);
    }
    return result == OtaResult::Ok ? receiver.finish() : result;
}

}  // namespace hal::internal
