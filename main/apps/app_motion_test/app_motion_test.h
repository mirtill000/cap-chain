/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/flight/camera.h>
#include <apps/common/flight/flight_model.h>
#include <apps/common/key_manager/key_manager.h>
#include <apps/common/motion/axis_check.h>
#include <apps/common/motion/motion_sensor.h>
#include <apps/common/particles/particles.h>
#include <cstdint>
#include <mooncake.h>

// Shows what the games know about the movements of the device, and checks the sensor.
class AppMotionTest : public mooncake::AppAbility {
public:
    AppMotionTest();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    enum class Page : std::uint8_t {
        Tilt,
        Turn,
        Flick,
        Flight,
        Check,
        Values,
        Sensitivity,
        Count,
    };

    void showPage(Page page);
    void act();
    void step(float seconds);
    void stepFlight(float seconds);
    void startFlight();
    void logCheck();
    void countFrame(std::uint32_t now);

    void draw();
    void drawTilt(int x, int y, int radius);
    void drawTurn();
    void drawFlick();
    void drawFlight();
    void drawCheck();
    void drawValues();
    void drawSensitivity();
    void drawFrame(const char* title, const char* hint);

    std::uint32_t _theme_color;
    input::KeyManager _key_manager;
    motion::MotionSensor _sensor;
    motion::AxisCheck _check;
    motion::Sensitivity _sensitivity = motion::Sensitivity::Normal;
    motion::Flick _flick             = motion::Flick::None;
    particles::Particles<48> _dots;
    flight::FlightModel _plane;
    flight::Camera _camera;
    Page _page                 = Page::Tilt;
    bool _answers              = true;
    bool _calibrating          = false;
    bool _inverted_pitch       = false;
    int _flicks                = 0;
    int _last_mark             = 0;
    float _pending             = 0.0F;
    std::uint32_t _last_frame  = 0;
    std::uint32_t _frames      = 0;
    std::uint32_t _frame_time  = 0;
    std::uint32_t _worst_frame = 0;
    int _fps                   = 0;
};
