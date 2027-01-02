/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include <apps/apps.h>
#include <apps/common/main_loop/main_loop.h>
#include <cstdint>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>
#include <memory>
#include <smooth_ui_toolkit.hpp>
#include <uitk/short_namespace.hpp>

using namespace mooncake;

extern "C" void app_main(void)
{
    mclog::set_level(mclog::level_info);
    mclog::set_time_format(mclog::time_format_unix_milliseconds);

    GetHAL().init();

    uitk::ui_hal::on_delay([](std::uint32_t ms) { GetHAL().delay(ms); });
    uitk::ui_hal::on_get_tick([]() { return GetHAL().millis(); });

    GetMooncake().installApp(std::make_unique<AppLauncher>());
    GetMooncake().installApp(std::make_unique<AppSettings>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppWeather>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppAlarms>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppAssistant>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppLists>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppPomodoroTimer>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppNightClock>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppRecorder>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppVoiceMemos>());
    launcher::installInFolder(launcher::Folder::Daily, std::make_unique<AppQr>());
    // Everything that commands other devices.
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppRemotes>());
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppQuickKeys>());
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppUniversal>());
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppBleRemote>());
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppIrCopy>());
    launcher::installInFolder(launcher::Folder::Control, std::make_unique<AppIrAnalyzer>());
    // Wi-Fi, the local network, then Bluetooth.
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppWifiScan>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppWifiSignal>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppWifiChannels>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppWifiGuard>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppLanDevices>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppLanPorts>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppBleScan>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppBleFinder>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppBleTrackers>());
    launcher::installInFolder(launcher::Folder::Lab, std::make_unique<AppBeacons>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppLight>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppStopwatch>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppImuBubbleLevel>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppMotionGuard>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppTuner>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppSoundMaker>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppSpectrum>());
    launcher::installInFolder(launcher::Folder::Tools, std::make_unique<AppNoise>());
    // What gathers the others. The folders of the games come before these.
    launcher::installInFolder(launcher::Folder::Games, std::make_unique<AppPet>());
    launcher::installInFolder(launcher::Folder::Games, std::make_unique<AppDailyChallenge>());
    launcher::installInFolder(launcher::Folder::Games, std::make_unique<AppTrophies>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppTinyPlanet>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppDeepDive>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppBlackHole>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppGoneFishing>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppMoonLander>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppSkiSlalom>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppMeteorField>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppSafeCracker>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppGyroPong>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppLighthouse>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppTeaTime>());
    launcher::installInFolder(launcher::Folder::Motion, std::make_unique<AppMarbleMaze>());
    launcher::installInFolder(launcher::Folder::Flying, std::make_unique<AppFlightSchool>());
    launcher::installInFolder(launcher::Folder::Flying, std::make_unique<AppPaperPilot>());
    launcher::installInFolder(launcher::Folder::Flying, std::make_unique<AppSkyGlider>());
    launcher::installInFolder(launcher::Folder::Flying, std::make_unique<AppMailPlane>());
    launcher::installInFolder(launcher::Folder::Flying, std::make_unique<AppFinalApproach>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppSnake>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppBricks>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppTiles>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppSequence>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppReflex>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppDice>());
    launcher::installInFolder(launcher::Folder::Classics, std::make_unique<AppYourTurn>());
    // With another Capitano nearby.
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppDuel>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppSeaBattle>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppLiarsDice>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppRingPong>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppSumo>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppTugOfWorlds>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppSafeHeist>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppDefuse>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppSpyCode>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppBlindPilot>());
    launcher::installInFolder(launcher::Folder::Duo, std::make_unique<AppPetVisit>());
    // Opened from the pages of Settings.
    launcher::installInFolder(launcher::Folder::Settings, std::make_unique<AppUpdate>());
    launcher::installInFolder(launcher::Folder::Settings, std::make_unique<AppMotionTest>());
    launcher::installInFolder(launcher::Folder::Settings, std::make_unique<AppI2cScan>());

    while (true) {
        GetHAL().feedTheDog();
        main_loop::update();
    }
}
