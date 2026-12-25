/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "storage_migration.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <diskio_wl.h>
#include <diskio_impl.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_vfs_fat.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <memory>
#include <nvs.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <wear_levelling.h>

namespace {

constexpr char Tag[] = "HAL-MIGRATE";

// Position of "storage" in the V0.2 partition table. It is now inside ota_1.
constexpr std::uint32_t OldStorageAddress = 0x590000;
constexpr std::uint32_t OldStorageSize    = 0x270000;
constexpr char OldRoot[]                  = "/oldstore";

constexpr char NvsNamespace[]          = "capitano";
constexpr char ProgressKey[]           = "storage16";
constexpr std::uint8_t MaximumAttempts = 3;
constexpr std::uint8_t MigrationDone   = 0xFF;
constexpr std::uint8_t AppMagic        = 0xE9;
constexpr std::size_t CopyBuffer       = 16 * 1024;
constexpr int MaximumDirectoryDepth    = 4;

struct OldFile {
    std::string path;
    std::size_t size;
};

// Attempts made so far, or MigrationDone.
std::uint8_t readProgress()
{
    nvs_handle_t handle   = 0;
    std::uint8_t progress = 0;
    if (nvs_open(NvsNamespace, NVS_READONLY, &handle) == ESP_OK) {
        nvs_get_u8(handle, ProgressKey, &progress);
        nvs_close(handle);
    }
    return progress;
}

void writeProgress(std::uint8_t progress)
{
    nvs_handle_t handle = 0;
    esp_err_t result    = nvs_open(NvsNamespace, NVS_READWRITE, &handle);
    if (result == ESP_OK) {
        result = nvs_set_u8(handle, ProgressKey, progress);
        if (result == ESP_OK) {
            result = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (result != ESP_OK) {
        ESP_LOGW(Tag, "failed to record the migration: %s", esp_err_to_name(result));
    }
}

enum class MountResult : std::uint8_t {
    Mounted,
    Empty,
    Failed,
};

class OldVolume {
public:
    ~OldVolume()
    {
        if (_fs != nullptr) {
            f_mount(nullptr, _drive, 0);
            esp_vfs_fat_unregister_path(OldRoot);
        }
        if (_registered) {
            ff_diskio_unregister(_pdrv);
            ff_diskio_clear_pdrv_wl(_wl);
        }
        if (_wl != WL_INVALID_HANDLE) {
            wl_unmount(_wl);
        }
    }

    MountResult mount()
    {
        // The old area overlaps ota_1, so it cannot be registered as a partition.
        // Mounting may complete an interrupted wear levelling write, exactly as V0.2
        // does on every boot. Nothing here formats the volume or changes its files.
        _partition.flash_chip = esp_flash_default_chip;
        _partition.type       = ESP_PARTITION_TYPE_DATA;
        _partition.subtype    = ESP_PARTITION_SUBTYPE_DATA_FAT;
        _partition.address    = OldStorageAddress;
        _partition.size       = OldStorageSize;
        _partition.erase_size = 4096;
        std::strcpy(_partition.label, "oldstore");

        if (wl_mount(&_partition, &_wl) != ESP_OK) {
            _wl = WL_INVALID_HANDLE;
            return MountResult::Failed;
        }
        if (ff_diskio_get_drive(&_pdrv) != ESP_OK || ff_diskio_register_wl_partition(_pdrv, _wl) != ESP_OK) {
            return MountResult::Failed;
        }
        _registered = true;
        _drive[0]   = static_cast<char>('0' + _pdrv);

        const esp_vfs_fat_conf_t config = {.base_path = OldRoot, .fat_drive = _drive, .max_files = 2};
        if (esp_vfs_fat_register_cfg(&config, &_fs) != ESP_OK) {
            _fs = nullptr;
            return MountResult::Failed;
        }
        const FRESULT result = f_mount(_fs, _drive, 1);
        if (result == FR_NO_FILESYSTEM) {
            return MountResult::Empty;
        }
        return result == FR_OK ? MountResult::Mounted : MountResult::Failed;
    }

private:
    esp_partition_t _partition = {};
    wl_handle_t _wl            = WL_INVALID_HANDLE;
    BYTE _pdrv                 = 0xFF;
    bool _registered           = false;
    char _drive[3]             = {'0', ':', '\0'};
    FATFS* _fs                 = nullptr;
};

bool listFiles(const std::string& relative, int depth, const std::string& newRoot, std::vector<OldFile>& files)
{
    DIR* directory = opendir((OldRoot + relative).c_str());
    if (directory == nullptr) {
        return false;
    }
    bool success = true;
    while (const dirent* entry = readdir(directory)) {
        const std::string path = relative + "/" + entry->d_name;
        struct stat info       = {};
        if (stat((OldRoot + path).c_str(), &info) != 0) {
            success = false;
        } else if (S_ISDIR(info.st_mode)) {
            mkdir((newRoot + path).c_str(), 0775);
            success = depth < MaximumDirectoryDepth && listFiles(path, depth + 1, newRoot, files) && success;
        } else {
            files.push_back({path, static_cast<std::size_t>(info.st_size)});
        }
    }
    closedir(directory);
    return success;
}

using FilePointer = std::unique_ptr<FILE, int (*)(FILE*)>;

bool copyFile(const OldFile& file, const std::string& target, const std::string& temporary, std::uint8_t* buffer,
              const std::function<void(std::size_t)>& onCopied)
{
    struct stat info = {};
    if (stat(target.c_str(), &info) == 0) {
        // Copied by an earlier attempt, and possibly changed by the user since.
        return true;
    }
    FilePointer input(std::fopen((OldRoot + file.path).c_str(), "rb"), &std::fclose);
    FilePointer output(std::fopen(temporary.c_str(), "wb"), &std::fclose);
    if (!input || !output) {
        return false;
    }
    std::size_t copied = 0;
    while (true) {
        const std::size_t count = std::fread(buffer, 1, CopyBuffer, input.get());
        if (count > 0 && std::fwrite(buffer, 1, count, output.get()) != count) {
            return false;
        }
        copied += count;
        onCopied(count);
        vTaskDelay(1);
        if (count < CopyBuffer) {
            break;
        }
    }
    if (copied != file.size || std::fflush(output.get()) != 0 || fsync(fileno(output.get())) != 0 ||
        std::fclose(output.release()) != 0) {
        return false;
    }
    return std::rename(temporary.c_str(), target.c_str()) == 0;
}

}  // namespace

namespace hal::internal {

bool storageMigrationPending()
{
    if (readProgress() >= MaximumAttempts) {
        return false;
    }
    const esp_partition_t* storage =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "storage");
    const esp_partition_t* slot =
        esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
    std::uint8_t first_byte = 0;
    // An app in ota_1 means an update already replaced the old area.
    return storage != nullptr && storage->address != OldStorageAddress && slot != nullptr &&
           esp_ota_get_running_partition() != slot &&
           esp_partition_read(slot, 0, &first_byte, sizeof(first_byte)) == ESP_OK && first_byte != AppMagic;
}

bool migrateStorage(const char* storageRoot, const MigrationProgress& onProgress)
{
    auto volume        = std::make_unique<OldVolume>();
    const auto mounted = volume->mount();
    if (mounted == MountResult::Empty) {
        ESP_LOGI(Tag, "no data in the old storage area");
        writeProgress(MigrationDone);
        return true;
    }
    // Counted before copying, so that a crash here cannot repeat forever.
    writeProgress(static_cast<std::uint8_t>(readProgress() + 1));
    if (mounted == MountResult::Failed) {
        ESP_LOGE(Tag, "cannot read the old storage area");
        return false;
    }

    std::vector<OldFile> files;
    bool success      = listFiles("", 0, storageRoot, files);
    std::size_t total = 0;
    for (const auto& file : files) {
        total += file.size;
    }

    using Buffer = std::unique_ptr<std::uint8_t, void (*)(void*)>;
    Buffer buffer(static_cast<std::uint8_t*>(heap_caps_malloc(CopyBuffer, MALLOC_CAP_8BIT)), &heap_caps_free);
    if (!buffer) {
        return false;
    }

    // Long file names are disabled: 8.3 only.
    const std::string temporary = std::string(storageRoot) + "/migrate.tmp";
    std::size_t copied          = 0;
    int last_percent            = -1;
    for (const auto& file : files) {
        const bool file_copied =
            copyFile(file, storageRoot + file.path, temporary, buffer.get(), [&](std::size_t count) {
                copied += count;
                const int percent = total == 0 ? 100 : static_cast<int>(copied * 100U / total);
                if (percent != last_percent && onProgress) {
                    last_percent = percent;
                    onProgress(percent);
                }
            });
        if (!file_copied) {
            ESP_LOGE(Tag, "failed to copy %s", file.path.c_str());
            success = false;
        }
    }

    std::remove(temporary.c_str());

    ESP_LOGI(Tag, "copied %u bytes in %u files: %s", static_cast<unsigned>(copied), static_cast<unsigned>(files.size()),
             success ? "ok" : "incomplete, retrying on the next boot");
    if (success) {
        writeProgress(MigrationDone);
    }
    return success;
}

}  // namespace hal::internal
