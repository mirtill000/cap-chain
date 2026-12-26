/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/motion/axis_check.h>
#include <apps/common/motion/motion_input.h>
#include <random>
#include <simulated_motion.h>

using namespace motion;

namespace {

std::mt19937 generator(7);

struct Errors {
    Vector bias;
    float noise = 0.0F;
};

// The simulated device in a hand, read once for each frame.
struct Device {
    SimulatedMotion motion;
    MotionInput input;
    Errors errors;
    float frame = 1.0F / 30.0F;
    Sample sample;

    void run(float seconds, SimulatedMotion::Keys keys = {})
    {
        std::normal_distribution<float> noise(0.0F, 1.0F);
        const int frames = static_cast<int>(std::lround(seconds / frame));
        for (int index = 0; index < frames; ++index) {
            const auto output = motion.update(keys, frame);
            keys.flickForward = keys.flickBack = keys.stand = keys.level = false;

            const float shake = errors.noise;
            sample            = {{output.acceleration[0] + noise(generator) * shake * 0.002F,
                                  output.acceleration[1] + noise(generator) * shake * 0.002F,
                                  output.acceleration[2] + noise(generator) * shake * 0.002F},
                                 {output.rotation[0] + errors.bias.x + noise(generator) * shake * 0.1F,
                                  output.rotation[1] + errors.bias.y + noise(generator) * shake * 0.1F,
                                  output.rotation[2] + errors.bias.z + noise(generator) * shake * 0.1F}};
            input.update(sample, frame);
        }
    }
    void calibrate()
    {
        run(0.1F);
        input.startCalibration();
        run(1.0F);
        CHECK(!input.calibrating());
    }
};

SimulatedMotion::Keys key(bool SimulatedMotion::Keys::*member)
{
    SimulatedMotion::Keys keys;
    keys.*member = true;
    return keys;
}

using Keys = SimulatedMotion::Keys;

// Written by hand, not with the simulated device.
void signs()
{
    for (const float seconds : {0.005F, 0.033F}) {
        const auto after = [seconds](const Vector& start, const Vector& rotation, const Vector& end) {
            MotionInput input;
            input.update({start, {}}, seconds);
            input.startCalibration();
            for (float time = 0.0F; time < 1.0F; time += seconds) {
                input.update({start, {}}, seconds);
            }
            CHECK(!input.calibrating());
            // The accelerometer does not say anything during the turn: only the signs of the gyroscope count.
            for (float time = 0.0F; time < 0.2F - seconds / 2.0F; time += seconds) {
                input.update({{}, rotation}, seconds);
            }
            CHECK_NEAR(input.up().x, end.x, 0.03);
            CHECK_NEAR(input.up().y, end.y, 0.03);
            CHECK_NEAR(input.up().z, end.z, 0.03);
            return input;
        };
        const float half = std::sin(30.0F * 3.14159F / 180.0F);
        const float rest = std::cos(30.0F * 3.14159F / 180.0F);
        // Flat on the table, 30 degrees in 0.2 s.
        CHECK(after({0, 0, 1}, {0, 150, 0}, {half, 0, rest}).tiltX() <= -1.0F);
        CHECK(after({0, 0, 1}, {150, 0, 0}, {0, -half, rest}).tiltY() >= 1.0F);
        // Upright, turned clockwise: the upper left corner becomes the highest one.
        CHECK_NEAR(after({0, -1, 0}, {0, 0, -150}, {-half, -rest, 0}).angle(), 30.0, 1.0);
    }
}

void tilts()
{
    for (const bool standing : {false, true}) {
        Device device;
        device.errors = {{0.4F, -0.5F, 0.3F}, 1.0F};
        if (standing) {
            device.run(2.0F, key(&Keys::stand));
        }
        device.calibrate();
        CHECK(device.input.tiltX() == 0.0F && device.input.tiltY() == 0.0F);
        if (standing) {
            // Around the vertical gravity does not change: an upright device is steered by turning it like a wheel.
            device.run(0.2F, key(&Keys::clockwise));
            CHECK(device.input.tiltX() > 0.3F && std::abs(device.input.tiltDegreesY()) < 6.0F);
            device.run(0.4F, key(&Keys::counterclockwise));
            CHECK(device.input.tiltX() < -0.3F);
            continue;
        }
        device.run(1.5F, key(&Keys::right));
        CHECK_NEAR(device.input.tiltDegreesX(), 22.0, 2.5);
        CHECK(device.input.tiltX() > 0.75F && std::abs(device.input.tiltDegreesY()) < 6.0F);
        device.run(1.5F, key(&Keys::left));
        CHECK_NEAR(device.input.tiltDegreesX(), -22.0, 2.5);
        device.run(1.5F, key(&Keys::near));
        CHECK_NEAR(device.input.tiltDegreesY(), 22.0, 2.5);
        CHECK_NEAR(device.input.tiltDegreesX(), 0.0, 1.5);
        device.run(1.5F, key(&Keys::away));
        CHECK_NEAR(device.input.tiltDegreesY(), -22.0, 2.5);
        device.run(1.5F);
        CHECK(device.input.tiltX() == 0.0F && device.input.tiltY() == 0.0F);
        CHECK(device.input.takeFlick() == Flick::None);
    }
}

void sensitivity()
{
    float values[3] = {};
    int index       = 0;
    for (const float factor : {0.7F, 1.0F, 1.4F}) {
        Device device;
        device.input.setSensitivity(factor);
        device.calibrate();
        device.run(0.1F, key(&Keys::right));
        values[index++] = device.input.tiltX();
    }
    CHECK(values[0] > 0.0F && values[0] < values[1] && values[1] < values[2]);
}

void angles()
{
    for (const float frame : {0.001F, 1.0F / 60.0F, 1.0F / 30.0F, 1.0F / 20.0F}) {
        for (const bool standing : {false, true}) {
            Device device;
            device.frame  = frame;
            device.errors = {{0.4F, -0.5F, 0.4F}, 1.0F};
            if (standing) {
                device.run(2.0F, key(&Keys::stand));
            }
            device.calibrate();
            CHECK(device.input.upright() == standing);
            CHECK_NEAR(device.input.angle(), 0.0, 0.3);
            device.run(4.0F, key(&Keys::clockwise));
            CHECK_NEAR(device.input.turnRate(), 140.0, 2.0);
            device.run(1.0F);
            // The key turns by 140 degrees each second, starting and stopping gently.
            CHECK_NEAR(device.input.angle(), 560.0, 8.0);
            device.run(4.0F, key(&Keys::counterclockwise));
            device.run(1.0F);
            CHECK_NEAR(device.input.angle(), 0.0, 3.0);
            // A minute without movement.
            const float before = device.input.angle();
            device.run(60.0F);
            CHECK_NEAR(device.input.angle(), before, 2.0);
            device.input.resetAngle();
            CHECK(device.input.angle() == 0.0F);
            device.run(1.0F);
            CHECK_NEAR(device.input.angle(), 0.0, 0.5);
        }
    }
}

void gravityCorrects()
{
    // An error that appears after the calibration, in a hand that is never still.
    Device flat;
    flat.calibrate();
    flat.errors = {{0.0F, 0.0F, 3.0F}, 30.0F};
    flat.run(20.0F);
    CHECK(std::abs(flat.input.angle()) > 40.0F);

    Device standing;
    standing.run(2.0F, key(&Keys::stand));
    standing.calibrate();
    standing.errors = {{0.0F, 0.0F, 3.0F}, 30.0F};
    standing.run(20.0F);
    CHECK_NEAR(standing.input.angle(), 0.0, 4.0);

    // Raised and laid down again: no jump.
    Device moved;
    moved.calibrate();
    moved.run(2.0F, key(&Keys::clockwise));
    moved.run(0.5F);
    const float before = moved.input.angle();
    for (int count = 0; count < 4; ++count) {
        moved.run(2.0F, key(&Keys::stand));
        CHECK_NEAR(moved.input.angle(), before, 25.0);
    }
}

void slowTurnIsNotAnError()
{
    MotionInput input;
    const Sample still = {{0, 0, 1}, {}};
    input.startCalibration();
    for (int index = 0; index < 60; ++index) {
        input.update(still, 0.02F);
    }
    for (int index = 0; index < 500; ++index) {
        input.update({{0, 0, 1}, {0, 0, -2.0F}}, 0.02F);
    }
    CHECK_NEAR(input.angle(), 20.0, 0.5);
}

void flicks()
{
    for (const float frame : {1.0F / 60.0F, 1.0F / 30.0F}) {
        for (const bool standing : {false, true}) {
            Device device;
            device.frame = frame;
            if (standing) {
                device.run(2.0F, key(&Keys::stand));
                device.input.takeFlick();
            }
            device.calibrate();
            for (int count = 0; count < 5; ++count) {
                const bool back = count % 2 == 1;
                device.run(0.2F, key(back ? &Keys::flickBack : &Keys::flickForward));
                CHECK(device.input.takeFlick() == (back ? Flick::Back : Flick::Forward));
                CHECK(device.input.flickStrength() > 300.0F);
                device.run(1.0F);
                CHECK(device.input.takeFlick() == Flick::None);
            }
            device.run(2.0F, key(&Keys::clockwise));
            CHECK(device.input.takeFlick() == Flick::None);
        }
    }
    // Sideways, by hand.
    for (const float sign : {-1.0F, 1.0F}) {
        MotionInput input;
        for (const float rate : {0.0F, 200.0F, 450.0F, 300.0F, 50.0F, -400.0F, 0.0F}) {
            input.update({{0, 0, 1}, {0, rate * sign, 0}}, 0.03F);
        }
        CHECK(input.takeFlick() == (sign > 0.0F ? Flick::Left : Flick::Right));
        CHECK(input.takeFlick() == Flick::None);
    }
}

void rotations()
{
    // The panel is turned under the picture: the same movement gives the same result.
    const Sample picture = {{0.1F, -0.2F, 0.9F}, {10, 20, 30}};
    for (int rotation = 0; rotation < 4; ++rotation) {
        // Rotation 1 draws the picture turned clockwise by a quarter: its right side is at the bottom of the panel.
        Sample panel = picture;
        for (int count = 0; count < rotation; ++count) {
            for (Vector* vector : {&panel.acceleration, &panel.rotation}) {
                *vector = {-vector->y, vector->x, vector->z};
            }
        }
        const Sample back = toPicture(panel, rotation);
        CHECK_NEAR(back.acceleration.x, picture.acceleration.x, 0.0001);
        CHECK_NEAR(back.acceleration.y, picture.acceleration.y, 0.0001);
        CHECK_NEAR(back.rotation.x, picture.rotation.x, 0.0001);
        CHECK_NEAR(back.rotation.y, picture.rotation.y, 0.0001);
        CHECK_NEAR(back.rotation.z, picture.rotation.z, 0.0001);
    }
}

void calibrationInHand()
{
    // Always moving: ends anyway, and does not take the movement for an error of the gyroscope.
    MotionInput input;
    input.startCalibration();
    float seconds = 0.0F;
    while (input.calibrating() && seconds < 10.0F) {
        input.update({{0, 0, 1}, {60.0F * std::sin(seconds * 20.0F), 0, 0}}, 0.02F);
        seconds += 0.02F;
    }
    CHECK(seconds > 3.5F && seconds < 4.5F);
    // Nothing from the sensor, or nonsense.
    MotionInput empty;
    empty.startCalibration();
    std::uniform_real_distribution<float> anything(-2000.0F, 2000.0F);
    for (int index = 0; index < 1000; ++index) {
        empty.update({}, 0.02F);
    }
    for (int index = 0; index < 100000; ++index) {
        const auto value = [&anything]() { return anything(generator); };
        empty.update({{value() / 100, value() / 100, value() / 100}, {value(), value(), value()}}, value() / 1000);
        CHECK(std::isfinite(empty.angle()) && std::abs(empty.tiltX()) <= 1.0F && std::abs(empty.tiltY()) <= 1.0F);
        empty.takeFlick();
    }
}

using Change = Sample (*)(const Sample&);

AxisCheck guided(Change change)
{
    AxisCheck check;
    check.start();
    // Raising the right side lowers the left one.
    const std::array<std::pair<float, Keys>, 6> steps = {{{2.0F, {}},
                                                          {2.0F, key(&Keys::left)},
                                                          {3.0F, {}},
                                                          {2.0F, key(&Keys::away)},
                                                          {3.0F, {}},
                                                          {0.65F, key(&Keys::clockwise)}}};
    Device device;
    device.errors  = {{0.5F, -0.4F, 0.6F}, 1.0F};
    const auto run = [&device, &check, change](float seconds, const Keys& keys) {
        for (float time = 0.0F; time < seconds; time += device.frame) {
            device.run(device.frame, keys);
            check.update(change(device.sample), device.frame);
        }
    };
    for (const auto& [seconds, keys] : steps) {
        run(seconds, keys);
    }
    run(2.0F, {});
    return check;
}

void axisCheck()
{
    const AxisCheck good = guided([](const Sample& sample) { return sample; });
    for (const auto& result : good.results()) {
        CHECK(result.done && result.good);
    }
    CHECK(good.good() && good.step() == AxisCheck::Step::Done);

    // Every error is found.
    CHECK(!guided([](const Sample& s) {
               return Sample{{-s.acceleration.x, s.acceleration.y, s.acceleration.z}, s.rotation};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{{s.acceleration.x, -s.acceleration.y, s.acceleration.z}, s.rotation};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{{s.acceleration.x, s.acceleration.y, -s.acceleration.z}, s.rotation};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{{s.acceleration.y, s.acceleration.x, s.acceleration.z}, s.rotation};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{s.acceleration, {-s.rotation.x, s.rotation.y, s.rotation.z}};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{s.acceleration, {s.rotation.x, -s.rotation.y, s.rotation.z}};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{s.acceleration, {s.rotation.x, s.rotation.y, -s.rotation.z}};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{s.acceleration, {s.rotation.x * 2, s.rotation.y * 2, s.rotation.z * 2}};
           }).good());
    CHECK(!guided([](const Sample& s) {
               return Sample{{s.acceleration.x / 9.8F, s.acceleration.y / 9.8F, s.acceleration.z / 9.8F}, s.rotation};
           }).good());
}

}  // namespace

int main()
{
    signs();
    tilts();
    sensitivity();
    angles();
    gravityCorrects();
    slowTurnIsNotAnError();
    flicks();
    rotations();
    calibrationInHand();
    axisCheck();
    return finish();
}
