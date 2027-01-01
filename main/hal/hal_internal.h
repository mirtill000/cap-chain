/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <driver/i2c_master.h>
#include <esp_err.h>

#include <cstdint>
#include <ctime>

class M5IOE1;
class M5PM1;
enum class BleStart : std::uint8_t;

namespace hal::internal {

esp_err_t powerInit();
esp_err_t buttonInit();
esp_err_t rtcInit();
esp_err_t imuInit();
// Turns the motion sensor off when nobody reads it. The next reading turns it on.
void imuUpdate(std::uint32_t now);
esp_err_t rgbInit();
// In standby both LEDs, the colored one and the green one of the power chip, are off whatever the apps ask.
void ledsSetDark(bool dark);
// Called by the main loop: tries again what did not arrive, and looks at them every few seconds of standby.
void ledsCheck();
esp_err_t irInit();
esp_err_t displayBlankBacklight();
esp_err_t displayInit();
esp_err_t audioInit();
esp_err_t fsInit();
void wifiUpdate(std::uint32_t now);
bool wifiInit();
// Gives the memory of the Wi-Fi driver back until the next wifiInit(). False while Wi-Fi is in use.
bool wifiRelease();
// Turns Bluetooth on for one use at a time: prepare runs before the host starts, onReady in the host task.
BleStart bleStart(void (*onReady)(), bool (*prepare)() = nullptr);
void bleStop();
void otaUpdate(std::uint32_t now);

bool audioIsReady();
bool audioSetCapturePath(bool capturing);
// The microphone is in use.
bool audioIsCapturing();
// Stops the stream to the codec and turns the amplifier off. No sound may be playing.
bool audioSetResting(bool resting);
bool bleIsRunning();
bool backgroundIsBusy();
// A scan or the test of a network may be about to start the driver.
bool wifiScanIsRunning();
bool linkIsRunning();
bool wifiJoinIsRunning();
// The motion sensor was read a moment ago.
bool imuIsAwake();
// Between the first and the last sleep of the processor.
bool isResting();
// The driver is not there.
bool wifiIsReleased();
// After some minutes of rest the panel and the codec have no current, and the two chips that control them sleep.
bool isDeepResting();
void endDeepRest();
// Lets the power chip and the pin expander sleep after a second without messages. pmic() and ioe() wake them.
bool chipsSetIdle(bool idle);
// During a deep rest the source is the one read by this.
void refreshPowerSource();
// During a deep rest the clock is not read again until this.
void forgetTime();
// Sets the clock to this time, from the network, unless it is already right.
bool rtcCorrect(std::time_t time);
void timeSyncUpdate(std::uint32_t now);
void checkupInit();
// The display must be asleep. Off, its content is lost.
bool displaySetPower(bool on);
// The audio must be resting. Whoever sets the codec turns it on.
bool audioSetPower(bool on);
// The red button was pressed while the processor was sleeping.
void powerButtonWoke();
void buttonsEnableWake();

i2c_master_bus_handle_t i2cBus();
// One message to the chip that drives the LED, and a few bytes from it or from the power chip. What is lost is for the
// caller: the libraries wait 50 ms before they try again, and a game stops for that time.
bool ioeSend(std::uint8_t first, const std::uint8_t* data, std::size_t size);
bool pmicRead(std::uint8_t address, std::uint8_t& value);
bool pmicRead(std::uint8_t address, std::uint8_t* data, std::size_t size);
bool ioeRead(std::uint8_t address, std::uint8_t& value);
// The red button. Reading it makes the chip forget that it was pressed: whoever asks finds it in
// takePowerButtonPress().
bool readPowerButton(bool& down);
bool takePowerButtonPress();
M5PM1* pmic();
M5IOE1* ioe();

}  // namespace hal::internal
