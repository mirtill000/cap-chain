/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "folders.h"

#include <array>
#include <assets/assets.h>
#include <cstddef>
#include <unordered_map>
#include <utility>

namespace {

struct FolderInfo {
    const char* name;
    const gfx_image_dsc_t* icon;
    std::uint32_t color;
    std::optional<launcher::Folder> parent;
};

// Same order as launcher::Folder.
std::array<FolderInfo, launcher::FolderCount> folder_infos = {{
    {"Favorites", &image_folder_favorites, 0xFFC9D8, {}},
    {"Daily", &image_folder_daily, 0xFFE7A3, {}},
    {"Control", &image_folder_control, 0xFFD9B0, {}},
    {"Lab", &image_folder_lab, 0xBFE8F0, {}},
    {"Tools", &image_folder_tools, 0xC6D3F2, {}},
    {"Games", &image_folder_games, 0xFFCDBD, {}},
    {"Motion", &image_folder_motion, 0xD9D0F5, launcher::Folder::Games},
    {"Flying", &image_folder_flying, 0xCFE4FA, launcher::Folder::Games},
    {"Classics", &image_folder_classics, 0xCDEBC8, launcher::Folder::Games},
    {"Two Players", &image_folder_duo, 0xDAD9F6, launcher::Folder::Games},
}};

// -1 already means "no app" in Mooncake.
constexpr int FirstFolderItemId = -2;

std::unordered_map<int, launcher::Folder> app_folders;

}  // namespace

namespace launcher {

void installInFolder(Folder folder, std::unique_ptr<mooncake::AppAbility> app)
{
    app_folders[mooncake::GetMooncake().installApp(std::move(app))] = folder;
}

std::optional<Folder> folderOf(int appId)
{
    const auto entry = app_folders.find(appId);
    return entry == app_folders.end() ? std::nullopt : std::optional<Folder>(entry->second);
}

std::optional<Folder> parentOf(Folder folder)
{
    const auto index = static_cast<std::size_t>(folder);
    return index < folder_infos.size() ? folder_infos[index].parent : std::nullopt;
}

const char* folderName(Folder folder)
{
    const auto index = static_cast<std::size_t>(folder);
    return index < folder_infos.size() ? folder_infos[index].name : "Settings";
}

std::vector<mooncake::AppProps_t> folderItems(std::optional<Folder> parent)
{
    std::vector<mooncake::AppProps_t> items;
    for (std::size_t index = 0; index < folder_infos.size(); ++index) {
        auto& info = folder_infos[index];
        if (info.parent != parent) {
            continue;
        }
        mooncake::AppProps_t item;
        item.info.name     = info.name;
        item.info.icon     = const_cast<gfx_image_dsc_t*>(info.icon);
        item.info.userData = &info.color;
        item.appID         = FirstFolderItemId - static_cast<int>(index);
        items.push_back(std::move(item));
    }
    return items;
}

std::optional<Folder> folderFromItemId(int itemId)
{
    const int index = FirstFolderItemId - itemId;
    if (index < 0 || index >= static_cast<int>(folder_infos.size())) {
        return std::nullopt;
    }
    return static_cast<Folder>(index);
}

std::uint32_t folderColor(Folder folder)
{
    return folder_infos[static_cast<std::size_t>(folder)].color;
}

}  // namespace launcher
