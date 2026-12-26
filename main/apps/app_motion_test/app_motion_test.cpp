/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_motion_test.h"

#include <M5GFX.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/flight/flight_view.h>
#include <apps/common/screen_off/screen_off.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>

using namespace motion;

namespace {

constexpr std::uint32_t BackgroundColor = 0xDEE2FA;
constexpr std::uint32_t SurfaceColor    = 0xF9FAFF;
constexpr std::uint32_t TextColor       = 0x3F4A8A;
constexpr std::uint32_t SecondaryColor  = 0x7780B4;
constexpr std::uint32_t AccentColor     = 0x8C9AEA;
constexpr std::uint32_t TrackColor      = 0xC9D0F4;
constexpr std::uint32_t GoodColor       = 0x4FA878;
constexpr std::uint32_t BadColor        = 0xD96A6A;

constexpr float StepSeconds    = 1.0F / 60.0F;
constexpr float LongestPending = 0.1F;
constexpr int Center           = 120;
constexpr int MarkDegrees      = 30;
constexpr float Radians        = 3.14159265F / 180.0F;

constexpr float TreeSpacing = 55.0F;
constexpr int TreeRange     = 4;
constexpr float LowestPlane = 8.0F;

const lgfx::LVGLFont TinyFont{&font_noto_sans_semibold_14};
const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont LargeFont{&font_noto_sans_semibold_32};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

void write(lgfx::LGFX_Sprite& canvas, const char* text, int x, int y, const lgfx::LVGLFont& font, std::uint32_t color,
           std::uint32_t background, lgfx::textdatum_t datum = lgfx::textdatum_t::middle_center)
{
    canvas.setFont(&font);
    canvas.setTextDatum(datum);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text, x, y);
}

const char* nameOf(Flick flick)
{
    switch (flick) {
        case Flick::Forward:
            return "Forward";
        case Flick::Back:
            return "Back";
        case Flick::Left:
            return "Left";
        case Flick::Right:
            return "Right";
        default:
            return "Flick the wrist";
    }
}

const char* nameOf(Sensitivity sensitivity)
{
    switch (sensitivity) {
        case Sensitivity::Low:
            return "Low";
        case Sensitivity::High:
            return "High";
        default:
            return "Normal";
    }
}

}  // namespace

AppMotionTest::AppMotionTest() : _theme_color(BackgroundColor)
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Motion Test";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_motion_test);
    app_info.userData = &_theme_color;
}

void AppMotionTest::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppMotionTest::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager    = {};
    _sensitivity    = loadSensitivity();
    _inverted_pitch = loadInvertedPitch();
    _answers        = true;
    _calibrating    = true;
    _flicks         = 0;
    _pending        = 0.0F;
    _last_frame     = 0;
    _fps            = 0;
    _check.start();
    _dots.clear();
    _sensor.start();
    showPage(Page::Tilt);
}

void AppMotionTest::onRunning()
{
    screen_off::stayOn();
    const auto event = _key_manager.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    constexpr int Count = static_cast<int>(Page::Count);
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        const int change = event == input::KeyEvent::Next ? 1 : Count - 1;
        showPage(static_cast<Page>((static_cast<int>(_page) + change) % Count));
    } else if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        act();
    }

    _answers = _sensor.update();
    step(_sensor.seconds());
    draw();
    GetHAL().presentGfx();
    countFrame(GetHAL().millis());
}

void AppMotionTest::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    showPage(Page::Tilt);
    GetHAL().logMemory("Motion Test");
}

void AppMotionTest::showPage(Page page)
{
    if (_frame_time > 0) {
        mclog::tagInfo(getAppInfo().name, "page {}: {} frames, {} fps, slowest {} ms", static_cast<int>(_page) + 1,
                       _frames, _frames * 1000U / _frame_time, _worst_frame);
    }
    _frames      = 0;
    _frame_time  = 0;
    _worst_frame = 0;
    _last_frame  = 0;
    _page        = page;
    _flick       = Flick::None;
    _sensor.input().takeFlick();
    if (page == Page::Turn) {
        _sensor.input().resetAngle();
        _last_mark = 0;
    } else if (page == Page::Flight) {
        startFlight();
    } else if (page == Page::Check) {
        _check.start();
    }
}

void AppMotionTest::act()
{
    switch (_page) {
        case Page::Tilt:
            _sensor.input().startCalibration();
            _calibrating = true;
            break;
        case Page::Turn:
            _sensor.input().resetAngle();
            _last_mark = 0;
            break;
        case Page::Flick:
            _flicks = 0;
            _flick  = Flick::None;
            break;
        case Page::Flight:
            _inverted_pitch = !_inverted_pitch;
            saveInvertedPitch(_inverted_pitch);
            break;
        case Page::Check:
            _check.start();
            break;
        case Page::Sensitivity:
            _sensitivity = static_cast<Sensitivity>((static_cast<int>(_sensitivity) + 1) % 3);
            saveSensitivity(_sensitivity);
            _sensor.input().setSensitivity(sensitivityFactor(_sensitivity));
            break;
        default:
            break;
    }
}

void AppMotionTest::step(float seconds)
{
    auto& input = _sensor.input();
    if (_calibrating && !input.calibrating()) {
        _calibrating = false;
        audio::play_effect({audio::EffectShape::Triangle, 660.0F, 990.0F, 0.12F, 0.25F, 0.0F});
    }

    if (_page == Page::Turn) {
        const int mark = rounded(input.angle() / static_cast<float>(MarkDegrees));
        if (mark != _last_mark) {
            _last_mark = mark;
            audio::play_effect({audio::EffectShape::Sine, mark % 3 == 0 ? 1200.0F : 800.0F, 600.0F, 0.03F, 0.3F, 0.0F});
        }
    }
    if (_page == Page::Flick) {
        const Flick flick = input.takeFlick();
        if (flick != Flick::None) {
            _flick = flick;
            ++_flicks;
            _dots.burst(Center, 104, 24, 300.0F, 0.9F, 10.0F, AccentColor, GetHAL().randomU32());
            audio::play_effect({audio::EffectShape::Noise, 2500.0F, 7000.0F, 0.16F, 0.3F, 0.0F});
            audio::play_effect({audio::EffectShape::Triangle, 520.0F, 1040.0F, 0.14F, 0.25F, 0.05F});
        }
    }
    if (_page == Page::Check && _check.step() != AxisCheck::Step::Done) {
        const auto before = _check.step();
        _check.update(_sensor.sample(), seconds);
        if (_check.step() != before) {
            const bool good = _check.results()[static_cast<std::size_t>(before)].good;
            audio::play_effect(
                {audio::EffectShape::Triangle, good ? 660.0F : 330.0F, good ? 990.0F : 220.0F, 0.15F, 0.3F, 0.0F});
            if (_check.step() == AxisCheck::Step::Done) {
                logCheck();
            }
        }
    }

    _pending = std::min(_pending + seconds, LongestPending);
    while (_pending >= StepSeconds) {
        _pending -= StepSeconds;
        _dots.step(StepSeconds, 160.0F, 1.5F);
        if (_page == Page::Flight) {
            stepFlight(StepSeconds);
        }
    }
}

void AppMotionTest::startFlight()
{
    flight::State state;
    state.height = 45.0F;
    state.speed  = 32.0F;
    _plane.start(state);
}

void AppMotionTest::stepFlight(float seconds)
{
    flight::Controls controls;
    controls.roll  = _sensor.input().tiltX();
    controls.pitch = _sensor.input().tiltY() * (_inverted_pitch ? -1.0F : 1.0F);
    controls.power = 0.65F;
    _plane.step(controls, {}, seconds);
    if (_plane.state().height < LowestPlane) {
        // Only a test: the ground cannot be touched.
        flight::State state = _plane.state();
        state.height        = LowestPlane;
        _plane.start(state);
    }
}

void AppMotionTest::logCheck()
{
    constexpr std::array<const char*, 4> Names = {"flat", "right side up", "near side up", "clockwise"};
    for (std::size_t index = 0; index < Names.size(); ++index) {
        const auto& result = _check.results()[index];
        mclog::tagInfo(getAppInfo().name, "check {}: {}, value {:.2f}, gyroscope {:.2f}, other axis {:.2f}",
                       Names[index], result.good ? "good" : "WRONG", result.value, result.gyroscope, result.other);
    }
    mclog::tagInfo(getAppInfo().name, "display rotation {}", GetHAL().getDisplayRotation());
}

void AppMotionTest::countFrame(std::uint32_t now)
{
    if (_last_frame != 0) {
        const std::uint32_t elapsed = now - _last_frame;
        ++_frames;
        _frame_time += elapsed;
        _worst_frame = std::max(_worst_frame, elapsed);
        if (_frames % 15 == 0) {
            _fps = static_cast<int>(_frames * 1000U / std::max<std::uint32_t>(_frame_time, 1));
        }
    }
    _last_frame = now;
}

/* --------------------------------- Drawing -------------------------------- */

void AppMotionTest::draw()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setTextSize(1);
    if (_page == Page::Flight) {
        drawFlight();
        return;
    }
    canvas.fillScreen(BackgroundColor);
    if (!_answers) {
        drawFrame("Motion Test", "");
        write(canvas, "No sensor", Center, Center, HeaderFont, TextColor, BackgroundColor);
        return;
    }
    switch (_page) {
        case Page::Tilt: {
            const auto& input = _sensor.input();
            drawTilt(Center, 108, 66);
            char text[40];
            std::snprintf(text, sizeof(text), "%d\u00B0  %d\u00B0", rounded(input.tiltDegreesX()),
                          rounded(input.tiltDegreesY()));
            drawFrame("Tilt", input.calibrating() ? "Hold still" : "OK to set level");
            write(canvas, text, Center, 188, HeaderFont, TextColor, BackgroundColor);
            break;
        }
        case Page::Turn:
            drawTurn();
            break;
        case Page::Flick:
            drawFlick();
            break;
        case Page::Check:
            drawCheck();
            break;
        case Page::Values:
            drawValues();
            break;
        default:
            drawSensitivity();
            break;
    }
}

void AppMotionTest::drawFrame(const char* title, const char* hint)
{
    auto& canvas = GetHAL().gfxCanvas();
    write(canvas, title, 20, 21, HeaderFont, TextColor, BackgroundColor, lgfx::textdatum_t::middle_left);
    char text[16];
    std::snprintf(text, sizeof(text), "%d fps", _fps);
    write(canvas, text, 220, 21, TinyFont, SecondaryColor, BackgroundColor, lgfx::textdatum_t::middle_right);
    write(canvas, hint, Center, 209, SmallFont, SecondaryColor, BackgroundColor);
    constexpr int Count = static_cast<int>(Page::Count);
    for (int page = 0; page < Count; ++page) {
        canvas.fillSmoothCircle(Center + (page * 2 - Count + 1) * 6, 229, 3,
                                page == static_cast<int>(_page) ? TextColor : TrackColor);
    }
}

void AppMotionTest::drawTilt(int x, int y, int radius)
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto& input = _sensor.input();
    canvas.fillSmoothCircle(x, y, radius, SurfaceColor);
    canvas.fillSmoothCircle(x, y, 22, TrackColor);
    canvas.fillSmoothCircle(x, y, 18, SurfaceColor);
    // The ball rolls to the lower side.
    float ball_x      = input.tiltX();
    float ball_y      = input.tiltY();
    const float reach = std::max(1.0F, std::hypot(ball_x, ball_y));
    const float room  = static_cast<float>(radius - 16);
    ball_x *= room / reach;
    ball_y *= room / reach;
    canvas.fillSmoothCircle(x + rounded(ball_x), y + rounded(ball_y), 13, AccentColor);
}

void AppMotionTest::drawTurn()
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto& input = _sensor.input();
    constexpr int Y   = 116;
    canvas.fillSmoothCircle(Center, Y, 74, SurfaceColor);
    // Turned back by the same angle, the dial stays still in the room.
    for (int mark = 0; mark < 360 / MarkDegrees; ++mark) {
        const float angle = (static_cast<float>(mark * MarkDegrees) - input.angle()) * Radians;
        const int x       = Center + rounded(std::sin(angle) * 60.0F);
        const int y       = Y - rounded(std::cos(angle) * 60.0F);
        canvas.fillSmoothCircle(x, y, mark == 0 ? 10 : (mark % 3 == 0 ? 5 : 3), mark == 0 ? AccentColor : TrackColor);
    }
    char text[24];
    std::snprintf(text, sizeof(text), "%d\u00B0", rounded(input.angle()));
    write(canvas, text, Center, Y - 6, LargeFont, TextColor, SurfaceColor);
    std::snprintf(text, sizeof(text), "%d\u00B0/s", rounded(input.turnRate()));
    write(canvas, text, Center, Y + 22, TinyFont, SecondaryColor, SurfaceColor);
    drawFrame("Turn", input.upright() ? "Upright, OK for zero" : "Flat, OK for zero");
}

void AppMotionTest::drawFlick()
{
    auto& canvas = GetHAL().gfxCanvas();
    for (const auto& dot : _dots.items()) {
        if (dot.alive()) {
            canvas.fillSmoothCircle(rounded(dot.x), rounded(dot.y), rounded(dot.currentRadius()), dot.color);
        }
    }
    constexpr int Y = 104;
    canvas.fillSmoothCircle(Center, Y, 46, SurfaceColor);
    if (_flick == Flick::None) {
        canvas.fillSmoothCircle(Center, Y, 12, TrackColor);
    } else {
        const int across = _flick == Flick::Left ? -1 : (_flick == Flick::Right ? 1 : 0);
        const int down   = _flick == Flick::Forward ? -1 : (_flick == Flick::Back ? 1 : 0);
        canvas.drawWideLine(Center - across * 20, Y - down * 20, Center + across * 20, Y + down * 20, 4.0F,
                            AccentColor);
        for (const int side : {-1, 1}) {
            canvas.drawWideLine(Center + across * 20, Y + down * 20, Center + across * 6 + down * side * 14,
                                Y + down * 6 + across * side * 14, 4.0F, AccentColor);
        }
    }
    drawFrame("Flick", "OK to clear");
    write(canvas, nameOf(_flick), Center, 168, HeaderFont, TextColor, BackgroundColor);
    if (_flicks > 0) {
        char text[40];
        std::snprintf(text, sizeof(text), "%d, last %d\u00B0/s", _flicks, rounded(_sensor.input().flickStrength()));
        write(canvas, text, Center, 189, TinyFont, SecondaryColor, BackgroundColor);
    }
}

void AppMotionTest::drawFlight()
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto& state = _plane.state();
    _camera.place({state.x, state.y, state.height}, state.heading, state.pitch, state.bank);
    flight::drawLandscape(canvas, _camera, {});

    // The same trees come back everywhere. Far ones first.
    const int column = rounded(state.x / TreeSpacing);
    const int row    = rounded(state.y / TreeSpacing);
    for (int ring = TreeRange; ring >= 0; --ring) {
        for (int y = -ring; y <= ring; ++y) {
            for (int x = -ring; x <= ring; ++x) {
                if (std::max(std::abs(x), std::abs(y)) != ring) {
                    continue;
                }
                const auto seed = static_cast<std::uint32_t>((column + x) * 7919 + (row + y) * 104729) * 2654435761U;
                const float shift_x = static_cast<float>(seed >> 24U) / 255.0F - 0.5F;
                const float shift_y = static_cast<float>(seed >> 16U & 255U) / 255.0F - 0.5F;
                const flight::Point base{(static_cast<float>(column + x) + shift_x * 0.7F) * TreeSpacing,
                                         (static_cast<float>(row + y) + shift_y * 0.7F) * TreeSpacing, 0.0F};
                if ((seed >> 8U & 7U) == 0U) {
                    const std::array<flight::Point, 4> field = {{{base.x - 16, base.y - 11, 0},
                                                                 {base.x + 16, base.y - 11, 0},
                                                                 {base.x + 16, base.y + 11, 0},
                                                                 {base.x - 16, base.y + 11, 0}}};
                    flight::drawShape(canvas, _camera, field.data(), field.size(), 0xF3E3A8);
                } else {
                    flight::drawTree(canvas, _camera, base, 10.0F + static_cast<float>(seed >> 8U & 7U), 0x86C58A,
                                     0xB08968);
                }
            }
        }
    }

    canvas.drawWideLine(96, 120, 111, 120, 2.0F, TextColor);
    canvas.drawWideLine(129, 120, 144, 120, 2.0F, TextColor);
    canvas.fillSmoothCircle(120, 120, 3, TextColor);

    canvas.fillSmoothRoundRect(12, 10, 216, 26, 13, SurfaceColor);
    write(canvas, "Flight", 26, 23, SmallFont, TextColor, SurfaceColor, lgfx::textdatum_t::middle_left);
    char text[40];
    std::snprintf(text, sizeof(text), "%d fps", _fps);
    write(canvas, text, 214, 23, TinyFont, SecondaryColor, SurfaceColor, lgfx::textdatum_t::middle_right);
    canvas.fillSmoothRoundRect(12, 188, 216, 44, 18, SurfaceColor);
    std::snprintf(text, sizeof(text), "%d m/s, %d m%s", rounded(state.speed), rounded(state.height),
                  state.stalled ? ", stall" : "");
    write(canvas, text, Center, 201, SmallFont, TextColor, SurfaceColor);
    write(canvas, _inverted_pitch ? "Pitch inverted, OK" : "Pitch normal, OK", Center, 220, TinyFont, SecondaryColor,
          SurfaceColor);
}

void AppMotionTest::drawCheck()
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto step   = _check.step();
    const char* title = "";
    const char* hint  = "OK to start again";
    if (step == AxisCheck::Step::Done) {
        title = _check.good() ? "All good" : "Something is wrong";
    } else if (_check.waitingForFlat()) {
        title = "Lay it flat, still";
    } else if (step == AxisCheck::Step::RaiseRight) {
        title = "Raise the right side";
    } else if (step == AxisCheck::Step::RaiseNear) {
        title = "Raise the near side";
    } else {
        title = "Turn right a quarter";
    }
    canvas.fillSmoothRoundRect(14, 40, 212, 40, 18, SurfaceColor);
    write(canvas, title, Center, 60, SmallFont, TextColor, SurfaceColor);

    constexpr std::array<const char*, 4> Names = {"Flat", "Right up", "Near up", "Turn"};
    for (std::size_t index = 0; index < Names.size(); ++index) {
        const auto& result        = _check.results()[index];
        const int y               = 99 + static_cast<int>(index) * 25;
        const std::uint32_t color = !result.done ? TrackColor : (result.good ? GoodColor : BadColor);
        canvas.fillSmoothCircle(26, y, 7, color);
        write(canvas, Names[index], 42, y, SmallFont, result.done ? TextColor : SecondaryColor, BackgroundColor,
              lgfx::textdatum_t::middle_left);
        if (!result.done) {
            continue;
        }
        char text[40];
        if (index == 0) {
            std::snprintf(text, sizeof(text), "%.2f g", static_cast<double>(result.value));
        } else if (index == 3) {
            std::snprintf(text, sizeof(text), "%d\u00B0", rounded(result.value));
        } else {
            std::snprintf(text, sizeof(text), "%d\u00B0 / %d\u00B0", rounded(result.value), rounded(result.gyroscope));
        }
        write(canvas, text, 220, y, SmallFont, TextColor, BackgroundColor, lgfx::textdatum_t::middle_right);
    }
    drawFrame("Check", hint);
}

void AppMotionTest::drawValues()
{
    auto& canvas                             = GetHAL().gfxCanvas();
    const auto& sample                       = _sensor.sample();
    const std::array<const char*, 3> names   = {"X", "Y", "Z"};
    const std::array<float, 3> accelerations = {sample.acceleration.x, sample.acceleration.y, sample.acceleration.z};
    const std::array<float, 3> rotations     = {sample.rotation.x, sample.rotation.y, sample.rotation.z};
    canvas.fillSmoothRoundRect(14, 64, 212, 124, 18, SurfaceColor);
    write(canvas, "g", 128, 50, SmallFont, SecondaryColor, BackgroundColor, lgfx::textdatum_t::middle_right);
    write(canvas, "\u00B0/s", 212, 50, SmallFont, SecondaryColor, BackgroundColor, lgfx::textdatum_t::middle_right);
    for (std::size_t index = 0; index < names.size(); ++index) {
        const int y = 88 + static_cast<int>(index) * 38;
        char text[16];
        write(canvas, names[index], 30, y, HeaderFont, AccentColor, SurfaceColor, lgfx::textdatum_t::middle_left);
        std::snprintf(text, sizeof(text), "%.2f", static_cast<double>(accelerations[index]));
        write(canvas, text, 128, y, HeaderFont, TextColor, SurfaceColor, lgfx::textdatum_t::middle_right);
        std::snprintf(text, sizeof(text), "%d", rounded(rotations[index]));
        write(canvas, text, 212, y, HeaderFont, TextColor, SurfaceColor, lgfx::textdatum_t::middle_right);
    }
    drawFrame("Values", "As seen on the screen");
}

void AppMotionTest::drawSensitivity()
{
    auto& canvas = GetHAL().gfxCanvas();
    drawTilt(Center, 96, 54);
    constexpr int Width = 68;
    const int selected  = static_cast<int>(_sensitivity);
    canvas.fillSmoothRoundRect(Center - Width * 3 / 2 - 4, 159, Width * 3 + 8, 34, 17, TrackColor);
    canvas.fillSmoothRoundRect(Center - Width * 3 / 2 + selected * Width, 163, Width, 26, 13, SurfaceColor);
    for (int index = 0; index < 3; ++index) {
        write(canvas, nameOf(static_cast<Sensitivity>(index)), Center + (index - 1) * Width, 176, SmallFont,
              index == selected ? TextColor : SecondaryColor, index == selected ? SurfaceColor : TrackColor);
    }
    drawFrame("Sensitivity", "OK to change");
}
