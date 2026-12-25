/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <esp_ota_ops.h>
#include <functional>
#include <mbedtls/sha256.h>
#include <string>

namespace hal::internal {

/*
 * Update package, little endian (written by tools/ota.py):
 *   0  char[8]   magic "CAPOTA01"
 *   8  u32       version, major << 16 | minor << 8 | patch
 *  12  u32       image size
 *  16  u8[32]    SHA-256 of the image
 *  48  u8[16]    zero
 *  64  u16       signature length
 *  66  u8[94]    ECDSA P-256 signature (DER) of the SHA-256 of bytes 0-63
 * 160  ...       ESP-IDF application image
 */
inline constexpr std::size_t OtaHeaderSize = 160;

struct OtaPackageInfo {
    std::uint32_t version   = 0;
    std::uint32_t imageSize = 0;
    std::uint8_t sha256[32] = {};
};

enum class OtaResult : std::uint8_t {
    Ok,
    Cancelled,
    Network,
    NotFound,
    Signature,
    Flash,
};

std::uint32_t parseOtaVersion(const char* text);
std::string formatOtaVersion(std::uint32_t version);

// Nothing in the header is trusted before the signature has been verified.
bool verifyOtaHeader(const std::uint8_t (&header)[OtaHeaderSize], const char* publicKeyPem, OtaPackageInfo& info);

// Writes a verified package to the inactive slot. The boot slot changes only in finish().
class OtaReceiver {
public:
    OtaReceiver();
    ~OtaReceiver();
    OtaReceiver(const OtaReceiver&)            = delete;
    OtaReceiver& operator=(const OtaReceiver&) = delete;

    OtaResult begin(const OtaPackageInfo& info);
    OtaResult write(const std::uint8_t* data, std::size_t size);
    OtaResult finish();

private:
    OtaPackageInfo _info;
    const esp_partition_t* _partition = nullptr;
    esp_ota_handle_t _handle          = 0;
    bool _open                        = false;
    std::uint32_t _received           = 0;
    mbedtls_sha256_context _sha;
};

// Read and verify the package header, then stop.
OtaResult fetchOtaInfo(const char* url, const char* publicKeyPem, const std::atomic<bool>& cancelled,
                       OtaPackageInfo& info);

// Install only the package announced by fetchOtaInfo().
OtaResult installOta(const char* url, const char* publicKeyPem, const std::atomic<bool>& cancelled,
                     const OtaPackageInfo& expected, const std::function<void(int percent)>& onProgress);

}  // namespace hal::internal
