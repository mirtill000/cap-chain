/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "service_question.h"
#include "wake_guard.h"

#include <apps/common/debug/display_fps.h>
#include <apps/common/audio/adpcm_clip.h>
#include <apps/common/ble/beacon.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace debugger {
class DebuggerReceiver;
}

namespace lgfx {
inline namespace v1 {
class LGFX_Sprite;
}
}  // namespace lgfx

class Button {
public:
    bool isPressed() const
    {
        return _pressed;
    }
    bool wasPressed() const
    {
        return _was_pressed;
    }
    bool wasReleased() const
    {
        return _was_released;
    }
    bool pressedFor(std::uint32_t ms) const;
    // As it is, also while the buttons are held back.
    bool isDown() const
    {
        return _down;
    }

private:
    friend class Hal;
    void update(std::uint32_t now, bool down, bool heldBack);

    bool _down = false;

    bool _pressed                  = false;
    bool _raw_pressed              = false;
    bool _was_pressed              = false;
    bool _was_released             = false;
    std::uint32_t _last_raw_change = 0;
    std::uint32_t _last_change     = 0;
    std::uint32_t _last_update     = 0;
};

struct ImuData {
    float accelX = 0.0f;
    float accelY = 0.0f;
    float accelZ = 0.0f;
    float gyroX  = 0.0f;
    float gyroY  = 0.0f;
    float gyroZ  = 0.0f;
};

struct RgbColor {
    std::uint8_t red   = 0;
    std::uint8_t green = 0;
    std::uint8_t blue  = 0;
};

// Of a captured signal, then of one to send or to save.
constexpr std::size_t IrMaximumPulseCount         = 512;
constexpr std::size_t IrMaximumSentPulseCount     = 1024;
constexpr std::size_t IrStoredSlotCount           = 144;
constexpr std::uint32_t IrDefaultCarrierFrequency = 38000;
constexpr std::uint16_t IrDefaultDutyPermille     = 333;

struct IrRawPulse {
    bool high                = false;
    std::uint32_t durationUs = 0;
};

struct IrRawSignal {
    std::uint32_t carrierFrequency = IrDefaultCarrierFrequency;
    std::uint16_t dutyPermille     = IrDefaultDutyPermille;
    std::vector<IrRawPulse> pulses;

    bool empty() const
    {
        return pulses.empty();
    }
};

enum class IrRawCaptureResult : std::uint8_t {
    Pending,
    Success,
    Timeout,
    Failed,
};

enum class RecorderCaptureResult : std::uint8_t {
    Recording,
    Complete,
    Failed,
};

enum class RecorderPlaybackResult : std::uint8_t {
    Playing,
    Finished,
    Failed,
};

inline constexpr std::size_t RecorderSlotCount    = 3;
inline constexpr std::uint32_t RecorderMaxSeconds = 60;

inline constexpr std::size_t RecorderWaveformPointCount = 9;
using RecorderWaveform                                  = std::array<std::uint8_t, RecorderWaveformPointCount>;

struct DateTime {
    std::uint16_t year   = 2026;
    std::uint8_t month   = 1;
    std::uint8_t day     = 1;
    std::uint8_t hour    = 0;
    std::uint8_t minute  = 0;
    std::uint8_t second  = 0;
    std::uint8_t weekday = 4;

    bool isValid() const;
};

enum class PowerSource : std::uint8_t {
    Unknown = 0,
    Battery,
    TypeC,
    Chain,
};

enum class WifiSignal : std::uint8_t {
    Off = 0,
    Low,
    Medium,
    High,
    Failed,
};

enum class WifiState : std::uint8_t {
    Off = 0,
    Scanning,
    Connecting,
    Connected,
    Configuring,
    Failed,
};

enum class WifiSecurity : std::uint8_t {
    Open,
    Wep,
    Wpa,
    Wpa2,
    Wpa3,
    Enterprise,
    Other,
};

// What another device sent.
struct LinkPacket {
    static constexpr std::size_t MaximumSize = 250;

    std::array<std::uint8_t, 6> from{};
    std::array<std::uint8_t, MaximumSize> data{};
    std::size_t size = 0;
};

struct WifiNetwork {
    // Empty for hidden networks.
    std::string ssid;
    std::array<std::uint8_t, 6> bssid = {};
    int rssi                          = 0;
    int channel                       = 0;
    WifiSecurity security             = WifiSecurity::Open;
};

// One sweep of all channels.
inline constexpr std::size_t MaximumSavedWifi = 10;

enum class WifiJoin : std::uint8_t {
    Off,
    Trying,
    Saved,
    WrongPassword,
    NotFound,
    Failed,
};

struct WifiGuardReport {
    std::vector<WifiNetwork> networks;
    // Deauthentication and disassociation frames, and the channel with most of them.
    int disconnections = 0;
    int busiestChannel = 0;
};

struct WifiStatus {
    WifiState state   = WifiState::Off;
    WifiSignal signal = WifiSignal::Off;
    int rssi          = 0;
    std::string ssid;
    std::string ipAddress;
    std::string apSsid;
    std::string apWebUrl;
};

// A device that answered on the connected network.
struct LanDevice {
    std::array<std::uint8_t, 4> address{};
    std::array<std::uint8_t, 6> hardwareAddress{};
    // Both can be empty.
    std::string name;
    std::string kind;
    bool router = false;
    bool self   = false;
};

struct HttpPost {
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    // Of the whole body.
    std::size_t size = 0;
    // Gives the next part, at most a few kilobytes. False when there is no more.
    std::function<bool(std::string& part)> body;
};

struct WebRequest {
    // What follows the address of the site.
    std::string path;
    std::string contentType;
    std::string body;
    bool post = false;
};

struct WebReply {
    std::string body;
    std::string type = "text/html; charset=utf-8";
    // Saved as a file with this name when not empty.
    std::string fileName = {};
    bool found           = true;
};

enum class GroveState : std::uint8_t {
    Ready,
    // A line stays low: short circuit, or a unit that is not I2C.
    LineLow,
    Failed,
};

struct GroveScan {
    GroveState state = GroveState::Ready;
    // Of 7 bits, in order.
    std::vector<std::uint8_t> addresses;
    // Found with the two signals exchanged.
    bool swapped = false;
};

struct MemoCapture {
    std::uint32_t seconds        = 0;
    std::uint32_t maximumSeconds = 0;
    // False at the end of the time or of the memory, and after an error.
    bool running = false;
    // The microphone stopped. What was recorded before is kept.
    bool failed = false;
    RecorderWaveform waveform{};
};

// Networks of location trackers recognized from their packets.
enum class BleTracker : std::uint8_t {
    None,
    FindMy,
    FindHub,
    SmartTag,
    Tile,
    // Follows the common rules against unwanted tracking.
    Other,
};

enum class TrackerOwner : std::uint8_t {
    Unknown,
    Near,
    Away,
};

struct BleDevice {
    // Empty when the device does not announce one.
    std::string name;
    // Most significant byte first.
    std::array<std::uint8_t, 6> address = {};
    // Changed by the device to avoid being recognized, usually every few minutes.
    bool privateAddress = false;
    bool connectable    = false;
    int rssi            = 0;
    // Bluetooth SIG company identifier, -1 when missing.
    int company = -1;
    // Time since the last packet.
    std::uint32_t ageMs = 0;
    BleTracker tracker  = BleTracker::None;
    TrackerOwner owner  = TrackerOwner::Unknown;
    ble::Beacon beacon;
};

enum class BleStart : std::uint8_t {
    Started,
    RadioBusy,
    // Bluetooth is not turned on when the internal heap is too small.
    NoMemory,
    Failed,
};

// Keys sent by the Bluetooth remote.
enum class BleKey : std::uint8_t {
    PlayPause,
    NextTrack,
    PreviousTrack,
    VolumeUp,
    VolumeDown,
    Mute,
    RightArrow,
    LeftArrow,
    // Starts a presentation.
    F5,
};

enum class OtaState : std::uint8_t {
    Idle,
    Checking,
    UpToDate,
    Available,
    Installing,
    Installed,
    Failed,
};

enum class OtaError : std::uint8_t {
    None,
    NoKey,
    Network,
    NotFound,
    Signature,
    Flash,
};

struct OtaStatus {
    OtaState state = OtaState::Idle;
    OtaError error = OtaError::None;
    int progress   = 0;
    // Version of the last package found.
    std::string version;
};

enum class DisplayRenderer : std::uint8_t {
    Gfx,
};

struct DeviceSettings {
    int backlightBrightness = 60;
    int displayRotation     = 0;
    std::string screensaver = "aquarium";
    // Without buttons, inside the apps. 0 keeps the display on.
    int screenOffSeconds  = 120;
    int speakerVolume     = 80;
    bool buttonSfxEnabled = true;
    std::string timezone  = "UTC0";
    bool use24HourClock   = true;
    bool autoTimeSync     = true;
};

// For Check-up. Memory in bytes.
struct DeviceCheckup {
    // Why the device started.
    std::string restart;
    // Empty when it never happened.
    std::string lastCrash;
    std::size_t memoryFree    = 0;
    std::size_t memoryLargest = 0;
    std::size_t memoryMinimum = 0;
    std::size_t externalFree  = 0;
    // Percent of the settings memory. Negative when unknown.
    int settingsUsed = -1;
};

class Hal {
public:
    ~Hal();

    void init();

    /* --------------------------------- System --------------------------------- */
    void delay(std::uint32_t ms);
    std::uint32_t millis();
    void feedTheDog();
    std::uint32_t randomU32();
    void restart();
    // Runs file or network work away from the main loop.
    // Writes free and smallest free memory in the log. Nothing in the simulator.
    void logMemory(const char* name);
    // Remembered by a crash.
    void noteOpenApp(const std::string& name);
    DeviceCheckup checkup();
    bool runInBackground(std::function<void()> work);

    /* --------------------------------- Update --------------------------------- */
    std::string otaCurrentVersion() const;
    // Empty when the other slot holds no usable version.
    std::string otaPreviousVersion() const;
    OtaStatus otaStatus() const;
    // Both run in the background and need a Wi-Fi connection.
    bool startOtaCheck();
    bool startOtaInstall();
    void cancelOta();
    // Selects the previous version for the next restart.
    bool restorePreviousVersion();

    /* -------------------------------- File system ----------------------------- */
    bool isFileSystemReady() const;
    std::string fileSystemPath(std::string_view relativePath = {}) const;
    std::size_t fileSystemCapacity() const;
    std::size_t fileSystemFreeSpace() const;
    bool ensureFileSystemDirectory(std::string_view relativePath) const;

    const DeviceSettings& deviceSettings() const
    {
        return _device_settings;
    }
    bool saveDeviceSettings(const DeviceSettings& settings);
    // Small texts kept by the apps: records, places, contents. Keys have at most 15 characters.
    std::string loadAppText(const char* key) const;
    bool saveAppText(const char* key, const std::string& text);

    /* --------------------------------- Display -------------------------------- */
    bool setDisplayRenderer(DisplayRenderer renderer);
    DisplayRenderer displayRenderer() const
    {
        return _display_renderer;
    }
    lgfx::LGFX_Sprite& gfxCanvas();
    void presentGfx();
    void setGfxPresentSuppressed(bool suppressed);
    // These are no-ops in normal builds; enable CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG to profile display output.
    void recordDisplayFrame()
    {
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
        _display_fps.recordFrame();
#endif
    }
    void updateDisplayFps()
    {
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
        _display_fps.update(millis());
#endif
    }
    bool setBackLightBrightness(int brightness);
    int getBackLightBrightness() const
    {
        return _backlight_brightness;
    }
    bool setDisplayRotation(int rotation);
    int getDisplayRotation() const
    {
        return _display_rotation;
    }

    /* ----------------------------------- RGB ---------------------------------- */
    bool setRgbColor(std::uint8_t red, std::uint8_t green, std::uint8_t blue);
    const RgbColor& getRgbColor() const
    {
        return _rgb_color;
    }

    /* --------------------------------- Button --------------------------------- */
    Button btnPwr;
    Button btnA;
    Button btnB;
    Button btnC;
    void updateButtonStates();
    // The buttons above look released while they are held back.
    void holdBackButtons(bool heldBack)
    {
        _buttons_held_back = heldBack;
    }
    // With the display asleep only two presses in a row count, not those of a pocket.
    void guardButtons(bool guarded)
    {
        _wake_guard.setGuarded(guarded);
    }
    bool wasPressIgnored()
    {
        return _wake_guard.ignored(millis());
    }
    // As of the last update, held back or not.
    bool anyButtonDown() const
    {
        return _any_button_down;
    }

    /* ----------------------------------- IMU ---------------------------------- */
    bool updateImuData();
    // The motion sensor counts the steps on its own, also while everything else rests. False when it does not answer.
    bool setStepCounting(bool enabled);
    // Since the device was turned on. Empty when it is not counting, or does not answer.
    std::optional<std::uint32_t> stepCount();
    const ImuData& getImuData() const
    {
        return _imu_data;
    }

    /* ----------------------------------- RTC ---------------------------------- */
    bool setTimezone(std::string_view timezone);
    bool getDateTime(DateTime& dateTime);
    bool setDateTime(const DateTime& dateTime);
    // Grows when the time or its zone is set, by hand or by the network. Not for small corrections, nor for daylight
    // saving time.
    std::uint32_t clockChanges() const
    {
        return _clock_changes;
    }
    void noteClockChange()
    {
        ++_clock_changes;
    }
    // Milliseconds since the network gave the time. Nothing since the start.
    std::optional<std::uint32_t> timeSyncAge();
    // Asks for it as soon as Wi-Fi is on, also with the automatic one off. The request ends with the answer.
    void requestTimeSync(bool wanted);
    bool isTimeSyncRequested() const;

    /* ---------------------------------- Power --------------------------------- */
    int getBatteryLevel();
    std::uint16_t getBatteryVoltage();
    std::uint16_t getInputVoltage();
    PowerSource getPowerSource();
    bool isBatteryCharging();

    /* ---------------------------------- Link ---------------------------------- */
    // A radio between devices of this kind, without a network. Not together with Wi-Fi or Bluetooth.
    // False while the radio is still busy with something else: to be tried again.
    bool startLink();
    void stopLink();
    std::array<std::uint8_t, 6> linkAddress();
    // To all of them when each byte of the address is 255.
    bool sendLink(const std::array<std::uint8_t, 6>& to, const std::uint8_t* data, std::size_t size);
    // Those that arrived, in order.
    bool receiveLink(LinkPacket& packet);

    /* ---------------------------------- Wi-Fi --------------------------------- */
    bool startWifiStation();
    bool stopWifiStation();
    bool startWifiConfigAp();
    bool stopWifiConfigAp();
    bool isWifiInitialized() const
    {
        return _wifi_initialized;
    }
    bool isWifiConfigMode() const
    {
        return _wifi_status.state == WifiState::Configuring;
    }
    WifiSignal getWifiSignal() const
    {
        return _wifi_status.signal;
    }
    bool isWifiConnected() const
    {
        return _wifi_status.state == WifiState::Connected;
    }
    WifiState getWifiState() const
    {
        return _wifi_status.state;
    }
    // Listens to the 2.4 GHz channels in turn, without transmitting, until stopped.
    // Not available while the station or the configuration AP is in use.
    bool startWifiScan();
    // Waits for the radio to be released.
    void stopWifiScan();
    // True once for each complete sweep.
    bool takeWifiScan(std::vector<WifiNetwork>& networks);
    // The same, also counting disconnection frames from their headers. Stopped by stopWifiScan().
    bool startWifiGuard();
    bool takeWifiGuard(WifiGuardReport& report);
    // Names of the networks saved in Settings.
    std::vector<std::string> savedWifiNames() const;
    bool removeSavedWifi(const std::string& name);
    // Tries a network without using it, and saves it when the password is right. Not while scanning.
    bool startWifiJoin(const std::string& name, const std::string& password);
    WifiJoin wifiJoin();
    void stopWifiJoin();
    // Looks for the devices of the connected network, at most 254 addresses around this one.
    bool startLanScan();
    // Must be called before Wi-Fi is turned off.
    void stopLanScan();
    // From 0 to 100.
    int lanScanProgress() const;
    // In order of appearance.
    std::vector<LanDevice> lanDevices();
    // Opens and closes a TCP connection to each port, sending nothing. Only for addresses of the connected network.
    bool startPortCheck(const std::array<std::uint8_t, 4>& address, std::vector<std::uint16_t> ports);
    // Must be called before Wi-Fi is turned off.
    void stopPortCheck();
    // From 0 to 100.
    int portCheckProgress() const;
    // The ports that answered, in order.
    std::vector<std::uint16_t> openPorts() const;
    // Asks each service what it is, without passwords or commands. Only for addresses of the connected network.
    bool startServiceCheck(const std::array<std::uint8_t, 4>& address, std::vector<ServiceRequest> requests);
    // Frees the answers.
    void stopServiceCheck();
    // From 0 to 100.
    int serviceCheckProgress() const;
    std::vector<ServiceAnswer> serviceAnswers() const;
    WifiStatus getWifiStatus() const
    {
        return _wifi_status;
    }
    bool setBatteryChargingEnabled(bool enabled);
    bool isBatteryChargingEnabled();
    bool setPortPowerEnabled(bool enabled);
    bool isPortPowerEnabled() const
    {
        return _port_power_enabled;
    }
    // Uses the Grove port as an I2C bus. The port gets 5 V, unless it is what powers the device.
    bool beginGroveI2c();
    // Waits for a scan in progress.
    void endGroveI2c();
    // Asks every address: call it away from the main loop.
    GroveScan scanGroveI2c();
    // Turns the device on after these seconds, if it is off by then. Zero cancels it.
    bool setWakeTimer(std::uint32_t seconds);
    // To be called in every cycle: when it is allowed, on battery and with nothing going on, the processor sleeps for a
    // moment. A button wakes it.
    void rest(bool allowed);
    // Gives back the Wi-Fi driver, that keeps the processor awake, when no app is using Wi-Fi.
    void releaseWifi();
    // Wi-Fi or Bluetooth is in use.
    bool radioIsOn();
    // Turns the device off, as the red button does. False when it stays on.
    bool powerOff();
    // Turns off the panel behind the light and both LEDs, and stops sending pictures.
    void setDisplayAsleep(bool asleep);
    bool setPowerButtonDoubleClickEnabled(bool enabled);
    bool isPowerButtonDoubleClickEnabled() const
    {
        return _power_button_double_click_enabled;
    }
    bool setIrPowerEnabled(bool enabled);
    bool isIrPowerEnabled() const
    {
        return _ir_power_enabled;
    }
    bool sendIrNec(std::uint16_t address, std::uint16_t command);
    bool beginIrRaw();
    void endIrRaw();
    bool startIrRawCapture(std::uint32_t timeoutMs);
    IrRawCaptureResult pollIrRawCapture(IrRawSignal& signal);
    void cancelIrRawCapture();
    bool sendIrRaw(const IrRawSignal& signal);
    bool loadIrRawSignal(std::size_t slot, IrRawSignal& signal);
    bool saveIrRawSignal(std::size_t slot, const IrRawSignal& signal);
    bool removeIrRawSignal(std::size_t slot);

    // Waits for the whole answer: call it away from the main loop. Certificates are verified.
    bool httpGet(const std::string& url, std::size_t maximumSize, std::string& body);
    // Sends a body made while it goes, and returns the HTTP status with its answer: 0 without one. Nothing is logged of
    // what is sent and received. Certificates are verified.
    int httpPost(const HttpPost& request, std::size_t maximumSize, std::string& answer,
                 const std::atomic<bool>& cancelled);
    // Sends a file with POST. Progress goes from 0 to 100.
    bool httpUpload(const std::string& url, const std::string& path, const std::string& name,
                    std::atomic<int>& progress, const std::atomic<bool>& cancelled);
    // Serves pages to the local network below an address that cannot be guessed, and returns that address.
    // The handler runs in another task. One server at a time.
    using WebHandler = std::function<WebReply(const WebRequest& request)>;
    std::string startWebSite(std::size_t maximumUpload, WebHandler handler);
    // The same with one form. The handler gets the submitted form and returns the page to show next.
    using WebFormHandler = std::function<std::string(const std::string& body)>;
    std::string startWebForm(std::string page, WebFormHandler onSubmit);
    // The handler is not called any more once this returns.
    void stopWebForm();

    /* -------------------------------- Bluetooth ------------------------------- */
    // Listens to advertising packets without transmitting. Never together with Wi-Fi.
    BleStart startBleScan();
    // Turns Bluetooth off and gives its memory back.
    void stopBleScan();
    // Devices heard since the start, forgetting those silent for a while.
    std::vector<BleDevice> bleDevices();
    // Offers a remote control to phones and computers. Never together with a scan or Wi-Fi.
    BleStart startBleRemote();
    void stopBleRemote();
    bool isBleRemoteConnected() const;
    // Accept a device that was never paired. Always true until the first one is.
    void setBleRemotePairing(bool allowed);
    bool isBleRemotePairing() const;
    // Presses and releases one key.
    bool sendBleKey(BleKey key);
    bool forgetBleRemotes();

    /* ---------------------------------- Audio --------------------------------- */
    bool setAudioSampleRate(std::uint32_t sampleRate);
    std::uint32_t getAudioSampleRate() const
    {
        return _audio_sample_rate;
    }
    bool setSpeakerVolume(int volume);
    int getSpeakerVolume() const
    {
        return _speaker_volume;
    }
    bool setSpeakerMuted(bool muted);
    bool isSpeakerMuted() const
    {
        return _speaker_muted;
    }
    void audioPlay(std::vector<std::int16_t>& samples, bool async = true);
    void audioStop();
    bool audioWrite(const std::int16_t* samples, std::size_t sampleCount);
    bool audioRead(std::int16_t* samples, std::size_t sampleCount);

    /* -------------------------------- Recorder -------------------------------- */
    bool beginRecorder();
    void endRecorder();
    bool hasRecorderClip(std::size_t slot) const;
    // Copies a part of a clip, from any task. Returns how many samples: zero at the end.
    std::size_t readRecorderClip(std::size_t slot, std::size_t first, std::int16_t* samples, std::size_t count) const;
    bool startRecorderCapture(std::size_t slot);
    RecorderCaptureResult pollRecorderCapture();
    bool finishRecorderCapture();
    void cancelRecorderCapture();
    bool startRecorderPlayback(std::size_t slot);
    RecorderPlaybackResult pollRecorderPlayback();
    void stopRecorderPlayback();
    RecorderWaveform getRecorderWaveform() const;

    // Listens to the microphone without keeping the sound. The speaker is off meanwhile.
    bool startSoundMeter();
    void stopSoundMeter();
    // From -96 to 0 dB of the largest signal, not a pressure. False until the first measure, and after an error.
    bool soundLevel(float& decibels) const;
    // The last samples heard, at most 2048, from the oldest. False until there are enough, and after an error.
    bool recentSound(std::int16_t* samples, std::size_t count) const;

    // Long recordings, compressed in memory while they are captured.
    bool startMemoCapture();
    MemoCapture memoCapture() const;
    // Nothing when it failed or is too short.
    std::shared_ptr<audio::AdpcmClip> finishMemoCapture();

private:
    bool initFileSystem();
    bool loadDeviceSettings();
    void applyDebuggerUpdates();
    void updateTimeSync(std::uint32_t now);
    void correctClock(std::time_t time);
    void setWifiSignalFromDebugger(WifiSignal signal);

    std::unique_ptr<debugger::DebuggerReceiver> _debugger_receiver;
    bool _buttons_held_back = false;
    bool _any_button_down   = false;
    WakeGuard _wake_guard;
    // Of the last picture, button or movement. The main loop hurries only for a while after it.
    static constexpr std::uint32_t IdleAfterMs = 500;
    static constexpr std::uint32_t IdleCycleMs = 8;
    std::uint32_t _busy_at                     = 0;
    bool _display_asleep                       = false;
    bool _picture_waiting                      = false;
    DeviceSettings _device_settings;
    std::uint32_t _clock_changes = 0;
    ImuData _imu_data;
    RgbColor _rgb_color;
    PowerSource _power_source        = PowerSource::TypeC;
    int _backlight_brightness        = 60;
    int _display_rotation            = 0;
    bool _gfx_present_suppressed     = false;
    int _battery_level               = 75;
    int _speaker_volume              = 80;
    std::uint16_t _battery_voltage   = 3975;
    std::uint16_t _input_voltage     = 5000;
    std::uint32_t _audio_sample_rate = 22050;
    bool _battery_charging           = true;
    WifiStatus _wifi_status;
    bool _wifi_initialized                   = false;
    bool _speaker_muted                      = true;
    bool _battery_charging_enabled           = true;
    bool _port_power_enabled                 = false;
    bool _power_button_double_click_enabled  = true;
    bool _ir_power_enabled                   = false;
    bool _ir_raw_initialized                 = false;
    bool _ir_raw_capture_active              = false;
    std::uint32_t _ir_raw_capture_started_at = 0;
    std::uint32_t _ir_raw_capture_timeout_ms = 0;
    bool _debug_btn_pwr_pressed              = false;
    bool _debug_btn_a_pressed                = false;
    bool _debug_btn_b_pressed                = false;
    bool _debug_btn_c_pressed                = false;
    bool _display_initialized                = false;
    bool _file_system_ready                  = false;
    std::string _file_system_root;
    DisplayRenderer _display_renderer = DisplayRenderer::Gfx;
#if CHAIN_CAPTAIN_DISPLAY_FPS_DEBUG
    display_debug::DisplayFpsMonitor _display_fps;
#endif
};

Hal& GetHAL();
