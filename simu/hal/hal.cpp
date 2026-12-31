/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "debugger/debugger_receiver.h"
#include "hal_internal.h"

#include <atomic>
#include <algorithm>
#include <cstdio>
#include <M5GFX.h>
#include <SDL2/SDL.h>
#include <array>
#include <apps/common/audio/audio.h>
#include <apps/common/splash/splash.h>
#include <cassert>
#include <cstdlib>
#include <memory>
#include <mooncake_log.h>
#include <random>
#include <string_view>
#include <thread>

namespace {

constexpr std::string_view Tag = "HAL";
std::unique_ptr<Hal> hal_instance;
M5GFX display;
std::unique_ptr<lgfx::LGFX_Sprite> gfx_canvas;

bool isLeapYear(std::uint16_t year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

std::uint8_t daysInMonth(std::uint16_t year, std::uint8_t month)
{
    static constexpr std::array<std::uint8_t, 12> MonthDays = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return MonthDays[month - 1];
}

std::atomic<std::uint32_t> fast_since{0};
std::atomic<std::uint32_t> skipped_ms{0};

std::uint32_t simulatedSpeed()
{
    static const char* const speed = std::getenv("CHAIN_CAPTAIN_SIMU_SPEED");
    return speed == nullptr ? 1U : static_cast<std::uint32_t>(std::max(1, std::atoi(speed)));
}

}  // namespace

namespace hal::internal {

bool audioInit();
void audioShutdown();
void recorderShutdown();

}  // namespace hal::internal

Hal& GetHAL()
{
    if (!hal_instance) {
        hal_instance = std::make_unique<Hal>();
    }
    return *hal_instance;
}

Hal::~Hal()
{
    hal::internal::recorderShutdown();
    hal::internal::audioShutdown();
}

bool DateTime::isValid() const
{
    const std::uint8_t max_day = daysInMonth(year, month);
    return year >= 2000 && year <= 2099 && max_day != 0 && day >= 1 && day <= max_day && hour < 24 && minute < 60 &&
           second < 60 && weekday < 7;
}

void Hal::init()
{
    mclog::tagInfo(Tag, "init");

    loadDeviceSettings();
    if (!setTimezone(_device_settings.timezone)) {
        mclog::tagWarn(Tag, "failed to apply timezone: {}", _device_settings.timezone);
    }
    if (!initFileSystem()) {
        mclog::tagWarn(Tag, "simulator file system unavailable; file-backed apps may be disabled");
    }

    constexpr int DisplayWidth  = 240;
    constexpr int DisplayHeight = 240;

    auto* panel          = new lgfx::Panel_sdl();
    auto config          = panel->config();
    config.memory_width  = DisplayWidth;
    config.panel_width   = DisplayWidth;
    config.memory_height = DisplayHeight;
    config.panel_height  = DisplayHeight;
    config.bus_shared    = false;
    panel->config(config);
    panel->setWindowTitle("Chain Captain Simulator");
    panel->setScaling(1, 1);

    display.init(panel);
    display.setRotation(_display_rotation);
    display.fillScreen(TFT_BLACK);

    gfx_canvas = std::make_unique<lgfx::LGFX_Sprite>(&display);
    gfx_canvas->setColorDepth(lgfx::color_depth_t::rgb565_nonswapped);
    if (gfx_canvas->createSprite(DisplayWidth, DisplayHeight) == nullptr) {
        mclog::tagError(Tag, "failed to allocate the shared display surface");
        std::abort();
    }
    gfx_canvas->fillScreen(TFT_BLACK);

    panel->addKeyCodeMapping(SDLK_q, 3);
    panel->addKeyCodeMapping(SDLK_e, 0);
    panel->addKeyCodeMapping(SDLK_a, 1);
    panel->addKeyCodeMapping(SDLK_d, 2);

    _display_initialized = true;

    _wifi_initialized = true;
    _wifi_status      = WifiStatus{};

    _debugger_receiver = std::make_unique<debugger::DebuggerReceiver>();
    _debugger_receiver->start();

    if (!hal::internal::audioInit()) {
        mclog::tagWarn(Tag, "simulator audio unavailable");
    }
    setSpeakerVolume(_device_settings.speakerVolume);
    setSpeakerMuted(false);

    // Seconds. The device always shows it.
    if (const char* seconds = std::getenv("CHAIN_CAPTAIN_SIMU_SPLASH"); seconds != nullptr) {
        const auto start = millis();
        const auto end   = start + static_cast<std::uint32_t>(std::atoi(seconds)) * 1000U;
        while (millis() < end) {
            splash::draw(*gfx_canvas, static_cast<float>(millis() - start) / 1000.0F, otaCurrentVersion());
            presentGfx();
            delay(20);
        }
    }
}

void Hal::delay(std::uint32_t ms)
{
    SDL_Delay(ms);
}

std::uint32_t Hal::millis()
{
    // CHAIN_CAPTAIN_SIMU_SPEED=60: while the display is off a minute lasts a second, to see what happens after hours.
    const std::uint32_t ticks = SDL_GetTicks();
    return ticks + skipped_ms + (fast_since == 0 ? 0U : (ticks - fast_since) * (simulatedSpeed() - 1U));
}

std::uint32_t Hal::randomU32()
{
    // The same numbers each time, to repeat a game.
    static const char* fixed = std::getenv("CHAIN_CAPTAIN_SIMU_RANDOM");
    static std::mt19937 repeated(fixed != nullptr ? static_cast<std::uint32_t>(std::strtoul(fixed, nullptr, 10)) : 0U);
    static std::random_device device;
    return fixed != nullptr ? repeated() : device();
}

bool Hal::runInBackground(std::function<void()> work)
{
    std::thread(std::move(work)).detach();
    return true;
}

void Hal::logMemory(const char*)
{
}

void Hal::feedTheDog()
{
    applyDebuggerUpdates();

    const std::uint32_t now = millis();
    updateTimeSync(now);
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    updateDisplayFps();
#endif
    const bool idle = now - _busy_at >= IdleAfterMs && audio::quiet() && !_ir_power_enabled;
    delay(idle ? IdleCycleMs : 1);
}

void Hal::applyDebuggerUpdates()
{
    if (_debugger_receiver == nullptr) {
        return;
    }

    debugger::StatusState state;
    if (_debugger_receiver->consumeStatusState(state)) {
        _battery_level            = state.level;
        _battery_voltage          = state.voltage_mv;
        _input_voltage            = state.input_voltage_mv;
        _battery_charging_enabled = state.charging_enabled;
        _battery_charging         = state.charging;
        WifiSignal wifi_signal    = WifiSignal::Off;
        switch (state.wifi_signal) {
            case debugger::WifiSignal::Low:
                wifi_signal = WifiSignal::Low;
                break;
            case debugger::WifiSignal::Medium:
                wifi_signal = WifiSignal::Medium;
                break;
            case debugger::WifiSignal::High:
                wifi_signal = WifiSignal::High;
                break;
            case debugger::WifiSignal::Failed:
                wifi_signal = WifiSignal::Failed;
                break;
            default:
                break;
        }
        setWifiSignalFromDebugger(wifi_signal);

        switch (state.power_source) {
            case debugger::BatteryPowerSource::Battery:
                _power_source = PowerSource::Battery;
                break;
            case debugger::BatteryPowerSource::TypeC:
                _power_source = PowerSource::TypeC;
                break;
            case debugger::BatteryPowerSource::Chain:
                _power_source = PowerSource::Chain;
                break;
            default:
                _power_source = PowerSource::Unknown;
                break;
        }

        mclog::tagInfo(Tag, "debug status: wifi={}, battery={}%, {} mV, charging={}",
                       static_cast<int>(_wifi_status.signal), _battery_level, _battery_voltage, _battery_charging);
    }

    debugger::ImuState imu_state;
    if (_debugger_receiver->consumeImuState(imu_state)) {
        _imu_data.accelX = imu_state.accel_x;
        _imu_data.accelY = imu_state.accel_y;
        _imu_data.accelZ = imu_state.accel_z;
        _imu_data.gyroX  = imu_state.gyro_x;
        _imu_data.gyroY  = imu_state.gyro_y;
        _imu_data.gyroZ  = imu_state.gyro_z;
    }

    debugger::ButtonUpdate button_update;
    if (_debugger_receiver->consumeButtonUpdate(button_update)) {
        switch (button_update.button) {
            case debugger::ButtonId::Power:
                _debug_btn_pwr_pressed = button_update.pressed;
                break;
            case debugger::ButtonId::A:
                _debug_btn_a_pressed = button_update.pressed;
                break;
            case debugger::ButtonId::B:
                _debug_btn_b_pressed = button_update.pressed;
                break;
            case debugger::ButtonId::C:
                _debug_btn_c_pressed = button_update.pressed;
                break;
        }
    }
}

bool Hal::setDisplayRenderer(DisplayRenderer renderer)
{
    _display_renderer = renderer;
    return _display_initialized;
}

lgfx::LGFX_Sprite& Hal::gfxCanvas()
{
    assert(gfx_canvas != nullptr && _display_renderer == DisplayRenderer::Gfx);
    return *gfx_canvas;
}

void Hal::presentGfx()
{
    if (!_display_initialized || _display_renderer != DisplayRenderer::Gfx || _gfx_present_suppressed) {
        return;
    }
    if (_display_asleep) {
        _picture_waiting = true;
        return;
    }
    _busy_at = millis();
    gfx_canvas->pushSprite(&display, 0, 0);

#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    GetHAL().recordDisplayFrame();
#endif
}

void Hal::setDisplayAsleep(bool asleep)
{
    _display_asleep = asleep;
    if (asleep) {
        fast_since = std::max<std::uint32_t>(SDL_GetTicks(), 1U);
    } else if (fast_since != 0) {
        skipped_ms += (SDL_GetTicks() - fast_since) * (simulatedSpeed() - 1U);
        fast_since = 0;
    }
    if (!asleep && _picture_waiting) {
        _picture_waiting = false;
        presentGfx();
    }
}

void Hal::setGfxPresentSuppressed(bool suppressed)
{
    _gfx_present_suppressed = suppressed;
}

bool Hal::startWifiStation()
{
    if (!_wifi_initialized) {
        mclog::tagWarn(Tag, "simulator Wi-Fi is not initialized");
        return false;
    }

    if (savedWifiNames().empty()) {
        mclog::tagWarn(Tag, "cannot start station without a saved network");
        return false;
    }

    _wifi_status.state  = WifiState::Off;
    _wifi_status.signal = WifiSignal::Off;
    _wifi_status.rssi   = 0;
    _wifi_status.ssid.clear();
    _wifi_status.ipAddress.clear();
    _wifi_status.apSsid.clear();
    _wifi_status.apWebUrl.clear();
    mclog::tagInfo(Tag, "simulator Wi-Fi station start requested (no backend)");
    return true;
}

bool Hal::stopWifiStation()
{
    if (!_wifi_initialized) {
        return false;
    }

    if (_wifi_status.state != WifiState::Configuring) {
        _wifi_status.state  = WifiState::Off;
        _wifi_status.signal = WifiSignal::Off;
        _wifi_status.rssi   = 0;
        _wifi_status.ssid.clear();
        _wifi_status.ipAddress.clear();
        mclog::tagInfo(Tag, "simulator Wi-Fi station stopped");
    }
    return true;
}

bool Hal::startWifiConfigAp()
{
    if (!_wifi_initialized) {
        mclog::tagWarn(Tag, "simulator Wi-Fi is not initialized");
        return false;
    }

    _wifi_status.state  = WifiState::Configuring;
    _wifi_status.signal = WifiSignal::Off;
    _wifi_status.rssi   = 0;
    _wifi_status.ssid.clear();
    _wifi_status.ipAddress.clear();
    _wifi_status.apSsid   = "Chain-Captain-Setup";
    _wifi_status.apWebUrl = "http://192.168.4.1";
    mclog::tagInfo(Tag, "simulator Wi-Fi config AP requested");
    return true;
}

bool Hal::stopWifiConfigAp()
{
    if (!_wifi_initialized) {
        return false;
    }

    _wifi_status = WifiStatus{};
    return true;
}

void Hal::setWifiSignalFromDebugger(WifiSignal signal)
{
    if (_wifi_status.state == WifiState::Configuring) {
        if (signal == WifiSignal::Low || signal == WifiSignal::Medium || signal == WifiSignal::High) {
            _wifi_status = WifiStatus{};
            mclog::tagInfo(Tag, "simulator Wi-Fi configuration completed");
        }
        return;
    }
    _wifi_status.signal = signal;

    switch (signal) {
        case WifiSignal::Low:
            _wifi_status.state = WifiState::Connected;
            _wifi_status.rssi  = -80;
            break;
        case WifiSignal::Medium:
            _wifi_status.state = WifiState::Connected;
            _wifi_status.rssi  = -70;
            break;
        case WifiSignal::High:
            _wifi_status.state = WifiState::Connected;
            _wifi_status.rssi  = -55;
            break;
        case WifiSignal::Failed:
            _wifi_status.state = WifiState::Failed;
            _wifi_status.rssi  = 0;
            break;
        case WifiSignal::Off:
        default:
            _wifi_status.state = WifiState::Off;
            _wifi_status.rssi  = 0;
            break;
    }
    const auto names  = savedWifiNames();
    _wifi_status.ssid = _wifi_status.state == WifiState::Connected && !names.empty() ? names.front() : "";
}

bool Hal::setBackLightBrightness(int brightness)
{
    _backlight_brightness = brightness < 0 ? 0 : (brightness > 100 ? 100 : brightness);
    // The window does not show it.
    if (std::getenv("CHAIN_CAPTAIN_SIMU_REST") != nullptr) {
        mclog::tagInfo("HAL", "light {}", _backlight_brightness);
    }
    return true;
}

bool Hal::setDisplayRotation(int rotation)
{
    if (!_display_initialized || rotation < 0 || rotation > 3) {
        return false;
    }
    display.setRotation(rotation);
    _display_rotation = rotation;
    return true;
}
