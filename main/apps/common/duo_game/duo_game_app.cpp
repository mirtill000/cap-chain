/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "duo_game_app.h"

#include "feel.h"
#include "this_device.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/frame_log/frame_log.h>
#include <apps/common/gfx/image.h>
#include <apps/common/motion_game/drawing.h>
#include <apps/common/screen_off/screen_off.h>
#include <assets/assets.h>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>
#include <vector>

namespace duo {

namespace {

constexpr int Center   = 120;
constexpr int IconTile = 112;

constexpr std::uint32_t IconBackground = 0xF4F4F5;
constexpr float LongestFrame           = 0.1F;
constexpr std::uint32_t FrameMs        = 33;
constexpr std::uint32_t CalibrationMs  = 500;
constexpr std::uint32_t RestartAfterMs = 700;
constexpr std::uint32_t RetryMs        = 500;
// The radio may still be busy with the weather of the dashboard.
constexpr std::uint32_t RadioMs  = 8000;
constexpr std::uint32_t SearchMs = 3 * 60 * 1000;
// The game waits when the other device is silent for this time.
constexpr std::uint32_t QuietMs = 1000;
constexpr int ByePackets        = 3;
// "Leave the game?": buttons meant for the game do not count, and without an answer the game goes on.
constexpr std::uint32_t AskGuardMs = 400;
constexpr std::uint32_t AskMs      = 10000;

constexpr std::uint8_t ReadyMark = 0;
// Then 1 or 0. A version that does not know it goes on playing.
constexpr std::uint8_t PauseMark = 2;
// Devices that somebody has already said yes to, the last one first.
constexpr char PeersKey[]          = "link_peers";
constexpr std::size_t MaximumPeers = 6;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

using motion_game::write;

std::vector<Address> loadPeers()
{
    std::vector<Address> peers;
    const std::string text = GetHAL().loadAppText(PeersKey);
    for (std::size_t start = 0; start + 12 <= text.size() && peers.size() < MaximumPeers; start += 13) {
        std::array<unsigned, 6> bytes{};
        if (std::sscanf(text.c_str() + start, "%2x%2x%2x%2x%2x%2x", &bytes[0], &bytes[1], &bytes[2], &bytes[3],
                        &bytes[4], &bytes[5]) != 6) {
            break;
        }
        Address address{};
        std::transform(bytes.begin(), bytes.end(), address.begin(),
                       [](unsigned byte) { return static_cast<std::uint8_t>(byte); });
        peers.push_back(address);
    }
    return peers;
}

void rememberPeer(const Address& address)
{
    auto peers = loadPeers();
    if (std::find(peers.begin(), peers.end(), address) != peers.end()) {
        return;
    }
    peers.insert(peers.begin(), address);
    if (peers.size() > MaximumPeers) {
        peers.pop_back();
    }
    std::string text;
    for (const auto& peer : peers) {
        char line[16] = {};
        std::snprintf(line, sizeof(line), "%02x%02x%02x%02x%02x%02x\n", peer[0], peer[1], peer[2], peer[3], peer[4],
                      peer[5]);
        text += line;
    }
    GetHAL().saveAppText(PeersKey, text);
}

}  // namespace

DuoGameApp::DuoGameApp(const GameInfo& info) : _info(info)
{
    auto& app_info    = setAppInfo();
    app_info.name     = _info.name;
    app_info.icon     = const_cast<gfx_image_dsc_t*>(_info.icon);
    app_info.userData = &_info.theme.background;
}

void DuoGameApp::onCreate()
{
    mclog::tagInfo(_info.name, "on create");
}

void DuoGameApp::onOpen()
{
    mclog::tagInfo(_info.name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(_info.name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    frame_log::meter().reset();
    _radio   = false;
    _session = {};
    _game    = createGame();
    show(State::Title, GetHAL().millis());
}

void DuoGameApp::onRunning()
{
    if (_game == nullptr) {
        return;
    }
    const std::uint32_t now = GetHAL().millis();
    frame_log::meter().turn(frame_log::clockNow());
    auto event = _key_manager.update();
    if (_asking) {
        answer(event, now);
        event = input::KeyEvent::None;
        if (_leave && !_asking) {
            close();
            return;
        }
    } else if (event == input::KeyEvent::Home && together()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        ask(true, now);
        event = input::KeyEvent::None;
    } else if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    {
        const frame_log::Timed timed(frame_log::Part::Radio);
        talk(now);
    }
    feel::update(now);
    if (_state == State::Calibrating || (_info.motion && (_state == State::Playing || _state == State::Waiting))) {
        if (const frame_log::Timed timed(frame_log::Part::Sensor); !_sensor.update()) {
            hangUp();
            show(State::NoSensor, now);
        }
    }
    if (_state == State::Playing) {
        play(now, event);
    } else if (event == input::KeyEvent::OkPressed) {
        press(now);
    } else if (_state == State::Calibrating && !_asking && !_sensor.input().calibrating() &&
               now - _since >= CalibrationMs) {
        audio::play_effect({audio::EffectShape::Triangle, 660.0F, 990.0F, 0.12F, 0.25F, 0.0F});
        _sensor.input().resetAngle();
        getReady(now);
    }

    const bool playing = _state == State::Playing;
    const bool still =
        _state == State::Title || _state == State::Over || _state == State::Alone || _state == State::NoSensor;
    if (_dirty || playing || (!still && now - _drawn_at >= FrameMs)) {
        _dirty    = false;
        _drawn_at = now;
        {
            const frame_log::Timed timed(frame_log::Part::Drawing);
            draw(now);
        }
        {
            const frame_log::Timed timed(frame_log::Part::Display);
            GetHAL().presentGfx();
        }
        if (playing && !paused()) {
            _game->shown(gameTime(GetHAL().millis()));
        }
    }
    if (!still) {
        screen_off::stayOn();
    }
    playing && !paused() ? countFrame(now) : static_cast<void>(_last_frame = 0);
}

void DuoGameApp::onClose()
{
    mclog::tagInfo(_info.name, "on close");
    if (!frame_log::meter().empty()) {
        frame_log::meter().save(_info.name);
        GetHAL().logMemory(_info.name);
    }
    if (_game != nullptr) {
        _game->alone();
    }
    hangUp();
    feel::stop();
    _game.reset();
}

void DuoGameApp::show(State state, std::uint32_t now)
{
    _state     = state;
    _since     = now;
    _dirty     = true;
    _last_tick = now;
    _pending   = 0.0F;
    _ok        = false;
    _tapped    = false;
    _held      = false;
    _previous  = false;
    _next      = false;
    _pressed_at.reset();
    _last_frame = 0;
    if (!together()) {
        _asking      = false;
        _peer_paused = false;
    }
}

/* --------------------------------- Leaving -------------------------------- */

bool DuoGameApp::together() const
{
    return _radio && (_state == State::Hint || _state == State::Calibrating || _state == State::Waiting ||
                      _state == State::Playing || _state == State::Over);
}

void DuoGameApp::ask(bool asking, std::uint32_t now)
{
    _asking   = asking;
    _leave    = false;
    _asked_at = now;
    _dirty    = true;
    _session.send({PauseMark, static_cast<std::uint8_t>(asking ? 1 : 0)});
    if (!asking && _state == State::Calibrating) {
        // The hand has moved.
        _sensor.start();
        _since = now;
    }
}

void DuoGameApp::answer(input::KeyEvent event, std::uint32_t now)
{
    if (now - _asked_at >= AskMs) {
        ask(false, now);
        return;
    }
    if (now - _asked_at < AskGuardMs) {
        return;
    }
    switch (event) {
        case input::KeyEvent::Previous:
        case input::KeyEvent::Next:
            _leave = event == input::KeyEvent::Next;
            _dirty = true;
            audio::play_ui_sfx(audio::UiSfx::Navigate);
            break;
        case input::KeyEvent::OkPressed:
            if (_leave) {
                _asking = false;
                audio::play_ui_sfx(audio::UiSfx::Back);
                break;
            }
            ask(false, now);
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            break;
        // Pressed twice by mistake: it does not leave.
        case input::KeyEvent::Home:
            ask(false, now);
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            break;
        default:
            break;
    }
}

/* ---------------------------------- Link ---------------------------------- */

void DuoGameApp::search(std::uint32_t now)
{
    hangUp();
    _round      = 0;
    _won        = 0;
    _lost       = 0;
    _ready      = false;
    _peer_ready = false;
    _tried_at   = now - RetryMs;
    show(State::Searching, now);
}

void DuoGameApp::hangUp()
{
    if (!_radio) {
        return;
    }
    if (const auto bye = _session.leave()) {
        for (int count = 0; count < ByePackets; ++count) {
            GetHAL().sendLink(bye->to, bye->data.data(), bye->size);
        }
        // They have to leave before the radio turns off.
        GetHAL().delay(10);
    }
    _session = {};
    GetHAL().stopLink();
    _radio = false;
}

void DuoGameApp::talk(std::uint32_t now)
{
    if (!_radio) {
        if (_state != State::Searching || now - _tried_at < RetryMs) {
            return;
        }
        _tried_at = now;
        _radio    = GetHAL().startLink();
        if (_radio) {
            Self self;
            self.address = GetHAL().linkAddress();
            self.device  = ThisDevice;
            self.motor   = HasMotor;
            self.nonce   = GetHAL().randomU32() | 1U;
            _session.start(_info.id, self, loadPeers(), now);
        } else if (now - _since >= RadioMs) {
            _why = "The radio is busy";
            show(State::Alone, now);
        }
        return;
    }
    LinkPacket arrived;
    while (GetHAL().receiveLink(arrived)) {
        _session.receive(arrived.from, arrived.data.data(), arrived.size, now);
    }
    listen(now);
    Packet packet;
    // Enough for a turn of the loop.
    for (int count = 0; count < 4 && _session.next(packet, now); ++count) {
        GetHAL().sendLink(packet.to, packet.data.data(), packet.size);
    }

    const auto state = _session.state();
    if (_state == State::Searching) {
        if (state == Session::State::Ready) {
            meet(now);
        } else if (state == Session::State::Searching && now - _since >= SearchMs) {
            hangUp();
            _why = "Nobody was found";
            show(State::Alone, now);
        }
    } else if (state == Session::State::Left || state == Session::State::Lost) {
        _why = state == Session::State::Left ? "The other one left" : "The link was lost";
        _game->alone();
        hangUp();
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        show(State::Alone, now);
    }
}

void DuoGameApp::listen(std::uint32_t now)
{
    Line line(_session);
    while (auto message = _session.takeMessage()) {
        if (message->empty()) {
            continue;
        }
        if (message->front() == ReadyMark) {
            _peer_ready = true;
            _dirty      = true;
            if (_state == State::Waiting) {
                begin(now);
            }
        } else if (message->front() == PauseMark && message->size() > 1) {
            _peer_paused = (*message)[1] != 0;
            _dirty       = true;
        } else if (message->front() == Line::GameMark && (_state == State::Playing || _state == State::Over)) {
            message->erase(message->begin());
            _game->receive(*message, line);
        }
    }
    if (const auto state = _session.takeState(); state && _state == State::Playing) {
        _game->receiveState(*state);
    }
}

void DuoGameApp::meet(std::uint32_t now)
{
    mclog::tagInfo(_info.name, "with {}, {}, seed {}", partnerName(), _session.host() ? "host" : "guest",
                   _session.seed());
    rememberPeer(_session.peer().address);
    audio::play_effect({audio::EffectShape::Triangle, 523.0F, 784.0F, 0.14F, 0.3F, 0.0F});
    audio::play_effect({audio::EffectShape::Triangle, 784.0F, 1047.0F, 0.2F, 0.3F, 0.13F});
    feel::pulse(0.7F);
    _game->prepare(round());
    show(State::Hint, now);
}

Round DuoGameApp::round() const
{
    Round round;
    round.number  = _round;
    round.seed    = (_session.seed() + static_cast<std::uint32_t>(_round)) * 2654435761U | 1U;
    round.host    = _session.host();
    round.partner = _session.peer();
    return round;
}

// The end of the address tells two equal devices apart.
std::string DuoGameApp::partnerName() const
{
    const auto& peer = _session.peer();
    char end[8]      = {};
    std::snprintf(end, sizeof(end), " %02X%02X", peer.address[4], peer.address[5]);
    return (peer.device == Device::StopWatch ? "StopWatch" : (peer.device == Device::Captain ? "Captain" : "Device")) +
           std::string(end);
}

void DuoGameApp::getReady(std::uint32_t now)
{
    _ready = true;
    _session.send({ReadyMark, static_cast<std::uint8_t>(_round)});
    if (_peer_ready) {
        begin(now);
    } else {
        show(State::Waiting, now);
    }
}

void DuoGameApp::begin(std::uint32_t now)
{
    _ready       = false;
    _peer_ready  = false;
    _paused_time = 0;
    _game->start(round(), now);
    show(State::Playing, now);
}

/* ---------------------------------- Play ---------------------------------- */

void DuoGameApp::press(std::uint32_t now)
{
    switch (_state) {
        case State::Searching:
            if (_session.state() == Session::State::Asking) {
                _session.accept();
                break;
            }
            return;
        case State::Hint:
        case State::Over:
            if (_state == State::Over && now - _since < RestartAfterMs) {
                return;
            }
            if (_state == State::Over) {
                ++_round;
                _game->prepare(round());
            }
            if (_info.motion) {
                _sensor.start();
                show(State::Calibrating, now);
            } else {
                getReady(now);
            }
            break;
        case State::Title:
        case State::Alone:
        case State::NoSensor:
            search(now);
            break;
        default:
            return;
    }
    audio::play_ui_sfx(audio::UiSfx::Confirm);
}

void DuoGameApp::play(std::uint32_t now, input::KeyEvent event)
{
    const std::uint32_t elapsed = now - _last_tick;
    _last_tick                  = now;
    if (paused()) {
        _paused_time += elapsed;
        _ok = _tapped = _held = _previous = _next = false;
        _pressed_at.reset();
        return;
    }
    const bool pressed =
        event == input::KeyEvent::OkPressed || event == input::KeyEvent::Previous || event == input::KeyEvent::Next;
    if (pressed && !_pressed_at) {
        _pressed_at = gameTime(now);
    }
    if (event == input::KeyEvent::OkPressed) {
        _ok   = true;
        _held = true;
    } else if (_held && !GetHAL().btnA.isPressed()) {
        _held   = false;
        _tapped = true;
    }
    _previous = _previous || event == input::KeyEvent::Previous || event == input::KeyEvent::PreviousRepeat;
    _next     = _next || event == input::KeyEvent::Next || event == input::KeyEvent::NextRepeat;
    if (_session.silence(now) >= QuietMs) {
        // Nothing moves until the other one is back.
        return;
    }

    Line line(_session);
    _pending += std::min(static_cast<float>(elapsed) / 1000.0F, LongestFrame);
    while (_pending >= StepSeconds && !_game->over()) {
        _pending -= StepSeconds;
        _game->step(
            {_sensor.input(), gameTime(now), _ok, _previous, _next, _pressed_at.value_or(gameTime(now)), _tapped},
            line);
        _ok       = false;
        _tapped   = false;
        _previous = false;
        _next     = false;
        _pressed_at.reset();
    }
    if (_game->over()) {
        const auto outcome = _game->outcome();
        _won += outcome == Outcome::Won ? 1 : 0;
        _lost += outcome == Outcome::Lost ? 1 : 0;
        audio::play_ui_sfx(outcome == Outcome::Lost ? audio::UiSfx::Boundary : audio::UiSfx::Confirm);
        feel::pulse(1.0F);
        show(State::Over, now);
    }
}

void DuoGameApp::countFrame(std::uint32_t now)
{
    if (_last_frame != 0) {
        frame_log::meter().count(now - _last_frame);
    }
    _last_frame = now;
}

/* --------------------------------- Drawing -------------------------------- */

void DuoGameApp::draw(std::uint32_t now)
{
    auto& canvas      = GetHAL().gfxCanvas();
    const auto& theme = _info.theme;
    canvas.setTextSize(1);
    switch (_state) {
        case State::Title:
            drawTitle(canvas);
            break;
        case State::Searching:
            drawSearch(canvas, now);
            break;
        case State::Hint:
            drawHint(canvas, now);
            break;
        case State::Calibrating:
            drawCalibration(canvas);
            break;
        case State::Waiting:
            drawWaiting(canvas, now);
            break;
        case State::Playing:
            _game->draw(canvas);
            if (_session.silence(now) >= QuietMs || _peer_paused) {
                gfx::fillSmoothRoundRect(canvas, 28, 100, 184, 40, 20, theme.text);
                write(canvas, _peer_paused ? "The other one paused" : "Waiting for the other", Center, 120, SmallFont,
                      0xFFFFFF, theme.text);
            }
            break;
        case State::Over: {
            _game->draw(canvas);
            const auto outcome = _game->outcome();
            std::string text   = _game->summary();
            if (outcome != Outcome::Together) {
                text = std::string(outcome == Outcome::Won ? "You win!" : "You lose") +
                       (_won + _lost > 1 ? "  " + std::to_string(_won) + " : " + std::to_string(_lost) : "");
            }
            drawCard(canvas, text, _game->result(), _peer_ready ? "Accept" : "Again");
            break;
        }
        case State::Alone:
            canvas.fillScreen(theme.background);
            drawCard(canvas, _why, _info.name, "Search");
            break;
        case State::NoSensor:
            canvas.fillScreen(theme.background);
            drawCard(canvas, "No motion sensor", _info.name, "Again");
            break;
    }
    if (_asking) {
        drawQuestion(canvas);
    }
}

void DuoGameApp::drawTitle(lgfx::LGFX_Sprite& canvas) const
{
    const auto& theme = _info.theme;
    canvas.fillScreen(theme.background);
    gfx::fillSmoothRoundRect(canvas, Center - IconTile / 2, 22, IconTile, IconTile, 26, IconBackground);
    const auto& icon = *_info.icon;
    gfx::drawImage(canvas, icon, Center - icon.width / 2, 22 + (IconTile - icon.height) / 2);
    write(canvas, _info.name, Center, 156, TitleFont, theme.text, theme.background);
    write(canvas, _info.caption, Center, 184, SmallFont, theme.secondary, theme.background);
    write(canvas, "OK to find the other", Center, 214, SmallFont, theme.text, theme.background);
}

void DuoGameApp::drawSearch(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const
{
    constexpr int Y   = 84;
    const auto& theme = _info.theme;
    const auto state  = _session.state();
    canvas.fillScreen(theme.background);
    const bool found = state == Session::State::Asking || state == Session::State::Waiting;
    // Two devices, with a wave that goes from one to the other.
    const float turn = static_cast<float>((now - _since) % 1500U) / 1500.0F;
    for (int index = 0; index < 3; ++index) {
        const float part = std::fmod(turn + static_cast<float>(index) / 3.0F, 1.0F);
        const int x      = Center - 26 + static_cast<int>(std::lround(52.0F * part));
        const int radius = 2 + static_cast<int>(std::lround(4.0F * std::sin(part * 3.1416F)));
        gfx::fillSmoothCircle(canvas, x, Y, radius, theme.accent);
    }
    for (const int side : {-1, 1}) {
        const bool lit = side < 0 || found;
        const int x    = Center + side * 66;
        gfx::fillSmoothRoundRect(canvas, x - 30, Y - 30, 60, 60, 16, lit ? theme.text : theme.secondary);
        gfx::fillSmoothRoundRect(canvas, x - 25, Y - 25, 50, 50, 12, lit ? theme.surface : theme.background);
        if (lit) {
            gfx::fillSmoothCircle(canvas, x - 9, Y - 3, 4, theme.text);
            gfx::fillSmoothCircle(canvas, x + 9, Y - 3, 4, theme.text);
        } else {
            write(canvas, "?", x, Y, TitleFont, theme.secondary, theme.background);
        }
    }
    const auto lines = [&](const std::string& first, const std::string& second, const std::string& third) {
        write(canvas, first.c_str(), Center, 146, HeaderFont, theme.text, theme.background);
        write(canvas, second.c_str(), Center, 178, SmallFont, theme.secondary, theme.background);
        write(canvas, third.c_str(), Center, 202, SmallFont, theme.secondary, theme.background);
    };
    if (state == Session::State::Asking) {
        lines(partnerName(), "Is it the one you want?", "OK to play together");
    } else if (state == Session::State::Waiting) {
        lines(partnerName(), "Press OK there too", "");
    } else if (_session.oldVersionNearby(now)) {
        lines("Another version", "Update Capitano", "on both devices");
    } else {
        lines("Searching...", std::string("Open ") + _info.name, "on the other one too");
    }
}

void DuoGameApp::drawHint(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const
{
    const auto& theme = _info.theme;
    canvas.fillScreen(theme.background);
    _game->drawHint(canvas, static_cast<float>(now - _since) / 1000.0F);
    write(canvas, _game->hint().c_str(), Center, 190, SmallFont, theme.text, theme.background);
    write(canvas, _peer_ready ? "OK, the other is ready" : "OK to start", Center, 216, SmallFont, theme.secondary,
          theme.background);
}

void DuoGameApp::drawCalibration(lgfx::LGFX_Sprite& canvas) const
{
    const auto& theme    = _info.theme;
    const float progress = _sensor.input().calibrationProgress();
    canvas.fillScreen(theme.background);
    gfx::fillSmoothCircle(canvas, Center, 96, 54, theme.surface);
    gfx::fillSmoothCircle(canvas, Center, 96, 10 + static_cast<int>(std::lround(progress * 36.0F)), theme.accent);
    write(canvas, "Hold it still", Center, 182, HeaderFont, theme.text, theme.background);
}

void DuoGameApp::drawWaiting(lgfx::LGFX_Sprite& canvas, std::uint32_t now) const
{
    const auto& theme = _info.theme;
    canvas.fillScreen(theme.background);
    for (int index = 0; index < 3; ++index) {
        const float phase = static_cast<float>(now % 60000U) * 0.005F - static_cast<float>(index) * 0.8F;
        gfx::fillSmoothCircle(canvas, Center + (index - 1) * 30,
                              100 - static_cast<int>(std::lround(8.0F * std::sin(phase))), 9, theme.accent);
    }
    write(canvas, "Ready!", Center, 152, TitleFont, theme.text, theme.background);
    write(canvas, "Waiting for the other", Center, 184, SmallFont, theme.secondary, theme.background);
}

void DuoGameApp::drawQuestion(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Width  = 208;
    constexpr int Height = 132;
    constexpr int X      = Center - Width / 2;
    constexpr int Y      = 54;
    const auto& theme    = _info.theme;
    gfx::fillSmoothRoundRect(canvas, X - 5, Y - 5, Width + 10, Height + 10, 27, theme.accent);
    gfx::fillSmoothRoundRect(canvas, X, Y, Width, Height, 22, theme.surface);
    write(canvas, "Leave the game?", Center, Y + 32, HeaderFont, theme.text, theme.surface);
    write(canvas, "It ends for both", Center, Y + 58, SmallFont, theme.secondary, theme.surface);
    for (const bool leave : {false, true}) {
        const int x       = leave ? Center + 49 : Center - 49;
        const bool chosen = leave == _leave;
        const auto color  = chosen ? theme.accent : theme.background;
        gfx::fillSmoothRoundRect(canvas, x - 44, Y + 82, 88, 36, 18, color);
        write(canvas, leave ? "Leave" : "Stay", x, Y + 100, SmallFont, chosen ? 0xFFFFFF : theme.text, color);
    }
}

void DuoGameApp::drawCard(lgfx::LGFX_Sprite& canvas, const std::string& caption, const std::string& title,
                          const char* button) const
{
    constexpr int Width  = 192;
    constexpr int Height = 132;
    constexpr int X      = Center - Width / 2;
    constexpr int Y      = 54;
    const auto& theme    = _info.theme;
    gfx::fillSmoothRoundRect(canvas, X - 5, Y - 5, Width + 10, Height + 10, 27, theme.accent);
    gfx::fillSmoothRoundRect(canvas, X, Y, Width, Height, 22, theme.surface);
    write(canvas, caption.c_str(), Center, Y + 24, SmallFont, theme.secondary, theme.surface);
    write(canvas, title.c_str(), Center, Y + 58, title.size() > 7 ? TitleFont : ScoreFont, theme.text, theme.surface);
    gfx::fillSmoothRoundRect(canvas, Center - 50, Y + 86, 100, 34, 17, theme.accent);
    write(canvas, button, Center, Y + 103, SmallFont, 0xFFFFFF, theme.accent);
}

}  // namespace duo
