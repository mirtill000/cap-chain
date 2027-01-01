/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_assistant.h"

#include "spoken_request.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_launcher/next_app.h>
#include <apps/app_lists/list_store.h>
#include <apps/app_pet/pet_clock.h>
#include <apps/common/audio/audio.h>
#include <apps/common/qr_view/qr_view.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

using namespace assistant;

namespace {

constexpr char KeyKey[]     = "ai_key";
constexpr char ModelKey[]   = "ai_model";
constexpr char AgreedKey[]  = "ai_agreed";
constexpr char AgreedText[] = "1";

constexpr std::uint32_t LongestMs = 30 * 1000;
constexpr std::uint32_t FrameMs   = 33;
// The last word is not cut by a finger that is too quick.
constexpr std::uint32_t TailMs = 250;
// Shorter than a word.
constexpr std::uint32_t ShortestSamplesPerSecond = 3;
constexpr std::uint32_t UnusedMs                 = 60 * 1000;
constexpr std::uint32_t RememberMs               = 5 * 60 * 1000;
constexpr std::uint32_t MinuteMs                 = 60 * 1000;
constexpr int CenterX                            = 120;

enum OptionRow : std::size_t {
    AccountRow,
    PrivacyRow,
    ForgetRow,
};

constexpr char Privacy[] =
    "What you say while OK is held goes to Gemini, a service of Google, with the time and the last answers. Google "
    "bills it to your key. The lists and the notes stay here. The key is kept on this device, not encrypted.";

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

void write(const lgfx::LVGLFont& font, const char* text, int y, std::uint32_t color)
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.setFont(&font);
    canvas.setTextColor(color);
    canvas.drawString(text, CenterX, y);
}

void prepareCanvas()
{
    auto& canvas = GetHAL().gfxCanvas();
    canvas.fillScreen(Theme.background);
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::middle_center);
    canvas.setBaseColor(Theme.background);
}

void drawMicrophone(int x, int y)
{
    auto& canvas = GetHAL().gfxCanvas();
    gfx::fillSmoothRoundRect(canvas, x - 11, y - 34, 22, 42, 11, 0xFFFFFF);
    gfx::fillArc(canvas, x, y - 4, 24, 19, 0, 180, 0xFFFFFF);
    gfx::fillSmoothCircle(canvas, x - 21, y - 4, 2, 0xFFFFFF);
    gfx::fillSmoothCircle(canvas, x + 21, y - 4, 2, 0xFFFFFF);
    gfx::fillSmoothRoundRect(canvas, x - 2, y + 18, 5, 14, 2, 0xFFFFFF);
    gfx::fillSmoothRoundRect(canvas, x - 13, y + 29, 26, 5, 2, 0xFFFFFF);
}

}  // namespace

AppAssistant::AppAssistant()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Assistant";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_assistant);
    app_info.userData = &_theme_color;
}

void AppAssistant::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppAssistant::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    if (!GetHAL().setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(getAppInfo().name, "failed to activate GFX renderer");
        close();
        return;
    }
    _key_manager = {};
    _account     = {GetHAL().loadAppText(KeyKey), GetHAL().loadAppText(ModelKey)};
    if (!isKey(_account.key)) {
        _account.key.clear();
    }
    if (!isModel(_account.model)) {
        _account.model = DefaultModel;
    }
    _agreed = GetHAL().loadAppText(AgreedKey) == AgreedText;
    show(_agreed ? Page::Talk : Page::Consent);
    // The button that opened it is still down: speak.
    _held =
        launcher::takeOpenedByHold(getAppInfo().name) && _agreed && !_account.key.empty() && GetHAL().anyButtonDown();
    if (_held) {
        startListening();
    }
}

void AppAssistant::onRunning()
{
    const std::uint32_t now = GetHAL().millis();
    _worker.poll();
    const auto event = _key_manager.update();
    if (event != input::KeyEvent::None) {
        _used_at = now;
    }
    switch (_page) {
        case Page::Consent:
            updateConsent(now, event);
            break;
        case Page::Talk:
            updateTalk(now, event);
            break;
        case Page::Listen:
            updateListening(now, event);
            break;
        case Page::Wait:
            updateWaiting(now, event);
            break;
        case Page::Reply:
            updateReply(now, event);
            break;
        case Page::Options:
            updateOptions(now, event);
            break;
        case Page::Edit:
            updateEditing(now, event);
            break;
    }
}

void AppAssistant::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");

    if (_page == Page::Listen) {
        GetHAL().finishMemoCapture();
    }
    cancel();
    GetHAL().stopWebForm();
    _connection.stop();
    _received.reset();
    _address.clear();
    _text.reset();
    _list.reset();
    _clip.reset();
    _undo    = {};
    _account = {};
    std::vector<Exchange>().swap(_exchanges);
    ::view::getToastManager().clear();
}

void AppAssistant::show(Page page)
{
    _page       = page;
    _dirty      = true;
    _confirming = false;
    _used_at    = GetHAL().millis();
    _text.reset();
    _list.reset();
    if (page == Page::Consent) {
        showText(Page::Consent, "Before you start", Privacy, _agreed ? "OK to go back" : "OK to agree");
    } else if (page == Page::Options) {
        _list = std::make_unique<::view::ListView>(Theme);
        refreshOptions();
    } else if (page == Page::Talk && !_account.key.empty()) {
        // It is ready when the question is.
        _connection.start();
    }
}

void AppAssistant::showText(Page page, const std::string& header, const std::string& text, const std::string& hint)
{
    _page = page;
    _list.reset();
    _text = std::make_unique<::view::TextView>(Theme);
    _text->show(header, text, hint);
}

void AppAssistant::updateConnection()
{
    const auto before = _connection.state();
    _dirty            = _connection.update() != before || _dirty;
    if (before != common::Connection::State::Off && GetHAL().millis() - _used_at >= UnusedMs) {
        // It would empty the battery. The next question connects again.
        _connection.stop();
        _dirty = true;
    }
}

/* --------------------------------- Consent -------------------------------- */

void AppAssistant::updateConsent(std::uint32_t now, input::KeyEvent event)
{
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (!_agreed) {
            close();
            return;
        }
        show(Page::Options);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_agreed) {
            show(Page::Options);
            return;
        }
        _agreed = true;
        if (!GetHAL().saveAppText(AgreedKey, AgreedText)) {
            mclog::tagWarn(getAppInfo().name, "the choice was not saved");
        }
        if (_account.key.empty()) {
            startEditing();
        } else {
            show(Page::Talk);
        }
        return;
    }
    _text->handleInput(event);
    _text->update(now);
}

/* ---------------------------------- Talk ---------------------------------- */

void AppAssistant::updateTalk(std::uint32_t now, input::KeyEvent event)
{
    updateConnection();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        close();
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        if (_account.key.empty()) {
            audio::play_ui_sfx(audio::UiSfx::Confirm);
            startEditing();
        } else {
            startListening();
        }
        return;
    }
    if (event == input::KeyEvent::Next || event == input::KeyEvent::Previous) {
        audio::play_ui_sfx(audio::UiSfx::Navigate);
        show(Page::Options);
        return;
    }
    const bool toast_moving = ::view::getToastManager().update(now);
    if (std::exchange(_dirty, false) || toast_moving) {
        drawTalk(now);
        ::view::getToastManager().draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}

void AppAssistant::drawTalk(std::uint32_t) const
{
    prepareCanvas();
    auto& canvas = GetHAL().gfxCanvas();
    gfx::fillSmoothCircle(canvas, CenterX, 88, 62, Theme.track);
    gfx::fillSmoothCircle(canvas, CenterX, 88, 52, Theme.accent);
    drawMicrophone(CenterX, 90);
    const bool ready = !_account.key.empty();
    write(TitleFont, ready ? "Hold OK and speak" : "OK to add your key", 176, Theme.text);
    using State       = common::Connection::State;
    const State state = _connection.state();
    write(SmallFont, state == State::NotSetUp || state == State::Failed ? _connection.message() : "Arrows for options",
          208, Theme.secondary);
}

/* --------------------------------- Listen --------------------------------- */

void AppAssistant::startListening()
{
    if (!GetHAL().startMemoCapture()) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        show(Page::Talk);
        ::view::pop_a_toast("Cannot record", ::view::ToastType::Error);
        return;
    }
    ::view::getToastManager().clear();
    _undo = {};
    _clip.reset();
    _text.reset();
    _connection.start();
    _page       = Page::Listen;
    _started_at = GetHAL().millis();
    _released_at.reset();
    drawListening();
}

void AppAssistant::updateListening(std::uint32_t now, input::KeyEvent event)
{
    screen_off::stayOn();
    alarms::service().hold();
    _connection.update();
    if (event == input::KeyEvent::Home) {
        GetHAL().finishMemoCapture();
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Talk);
        return;
    }
    // The one that opened the app gives no events.
    const bool let_go = _held ? !GetHAL().anyButtonDown() : event == input::KeyEvent::OkReleased;
    if (let_go && !_released_at) {
        _held        = false;
        _released_at = now;
    }
    if ((_released_at && now - *_released_at >= TailMs) || now - _started_at >= LongestMs ||
        !GetHAL().memoCapture().running) {
        finishListening();
        return;
    }
    if (now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        drawListening();
    }
}

void AppAssistant::drawListening() const
{
    const MemoCapture capture = GetHAL().memoCapture();
    prepareCanvas();
    auto& canvas = GetHAL().gfxCanvas();
    gfx::fillSmoothRoundRect(canvas, 20, 40, 200, 96, 24, Theme.surface);
    constexpr int Pitch = 20;
    const int points    = static_cast<int>(capture.waveform.size());
    for (int point = 0; point < points; ++point) {
        const int height = 12 + capture.waveform[static_cast<std::size_t>(point)] * 60 / 255;
        const int x      = CenterX + (point * 2 - points + 1) * Pitch / 2;
        gfx::fillSmoothRoundRect(canvas, x - 5, 88 - height / 2, 10, height, 5, Theme.accent);
    }
    write(TitleFont, "Listening...", 168, Theme.text);
    const std::uint32_t left = LongestMs - std::min(GetHAL().millis() - _started_at, LongestMs);
    const std::string hint   = left <= 10000 ? std::to_string((left + 999) / 1000) + " seconds left"
                                             : std::string(_held ? "Release to send" : "Release OK to send");
    write(SmallFont, hint.c_str(), 204, Theme.secondary);
    GetHAL().presentGfx();
}

void AppAssistant::finishListening()
{
    const bool failed = GetHAL().memoCapture().failed;
    _clip             = GetHAL().finishMemoCapture();
    if (_clip == nullptr || _clip->info().samples() * ShortestSamplesPerSecond < _clip->info().sampleRate) {
        _clip.reset();
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        show(Page::Talk);
        ::view::pop_a_toast(failed ? "Microphone error" : "Hold OK while you speak",
                            failed ? ::view::ToastType::Error : ::view::ToastType::Info);
        return;
    }
    startWaiting();
}

/* ---------------------------------- Wait ---------------------------------- */

void AppAssistant::startWaiting()
{
    _text.reset();
    _connection.start();
    _cancelled.reset();
    _page       = Page::Wait;
    _started_at = GetHAL().millis();
}

void AppAssistant::updateWaiting(std::uint32_t now, input::KeyEvent event)
{
    using State = common::Connection::State;
    screen_off::stayOn();
    const State state = _connection.update();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        cancel();
        show(Page::Talk);
        return;
    }
    if (_cancelled == nullptr) {
        if (state == State::Connected) {
            send();
        } else if (state != State::Connecting) {
            showProblem(state == State::NotSetUp ? "Set up Wi-Fi in Settings first." : "No connection to Wi-Fi.", true);
            return;
        }
    }
    if (now - _drawn_at >= FrameMs) {
        _drawn_at = now;
        drawWaiting(now);
    }
}

void AppAssistant::drawWaiting(std::uint32_t now) const
{
    prepareCanvas();
    auto& canvas = GetHAL().gfxCanvas();
    gfx::fillSmoothCircle(canvas, CenterX, 98, 52, Theme.surface);
    const float seconds = static_cast<float>(now - _started_at) / 1000.0F;
    for (int dot = 0; dot < 3; ++dot) {
        const float wave = std::max(0.0F, std::sin(seconds * 5.0F - static_cast<float>(dot) * 0.8F));
        gfx::fillSmoothCircle(canvas, CenterX + (dot - 1) * 26, 98 - static_cast<int>(std::lround(wave * 10.0F)), 8,
                              Theme.accent);
    }
    write(TitleFont, _cancelled == nullptr ? "Connecting..." : "Thinking...", 182, Theme.text);
    GetHAL().presentGfx();
}

void AppAssistant::send()
{
    const std::uint32_t now = GetHAL().millis();
    if (now - _answered_at >= RememberMs) {
        _exchanges.clear();
    }
    const std::int64_t seconds = pet::secondsNow(-1);
    auto text =
        requestText(_account.model, seconds < 0 ? std::nullopt : std::optional<std::int64_t>(seconds / 60), _exchanges);
    auto spoken = std::make_shared<SpokenRequest>(_clip, std::move(text.before), std::move(text.after));
    HttpPost request;
    request.url     = Address;
    request.headers = {
        {"Content-Type", "application/json"}, {"Api-Revision", Revision}, {"x-goog-api-key", _account.key}};
    request.size = spoken->size();
    request.body = [spoken](std::string& part) { return spoken->next(part); };

    _cancelled  = std::make_shared<std::atomic<bool>>(false);
    auto result = std::make_shared<Result>();
    _worker.post(
        [request = std::move(request), result, cancelled = _cancelled]() {
            std::string answer;
            result->status = GetHAL().httpPost(request, MaximumAnswerSize, answer, *cancelled);
            if (result->status != 200 || !parseReply(answer, result->reply)) {
                result->problem = problemText(result->status, answer);
                return false;
            }
            if (*cancelled) {
                return false;
            }
            lists::Lists lists        = lists::load();
            const lists::Lists before = lists;
            bool changed              = false;
            for (const auto& command : result->reply.commands) {
                result->lines.push_back(applyToLists(command, lists, changed).value_or(""));
            }
            if (changed) {
                result->notSaved = !lists::save(lists);
                result->before   = before;
            }
            return true;
        },
        [this, result](bool) { finishWaiting(*result); });
}

void AppAssistant::cancel()
{
    if (_cancelled != nullptr) {
        *_cancelled = true;
        _cancelled.reset();
    }
    _worker.detach();
}

void AppAssistant::finishWaiting(const Result& result)
{
    _cancelled.reset();
    _used_at = GetHAL().millis();
    mclog::tagInfo(getAppInfo().name, "status {}, {} commands after {} ms", result.status, result.reply.commands.size(),
                   _used_at - _started_at);
    if (result.problem != nullptr) {
        showProblem(result.problem, canRetry(result.status));
        return;
    }
    const auto& commands = result.reply.commands;
    _clip.reset();
    if (commands.size() == 1 && commands.front().kind == Command::Kind::ShowWeather) {
        // The page is still updated once before closing: nothing must be sent again.
        _page = Page::Talk;
        launcher::openNext("Weather", getAppInfo().name);
        close();
        return;
    }
    _undo       = {};
    _undo.lists = result.before;
    std::string text;
    for (std::size_t index = 0; index < commands.size(); ++index) {
        const std::string line = result.lines[index].empty() ? apply(commands[index]) : result.lines[index];
        text += (text.empty() ? "" : "\n") + line;
    }
    if (result.notSaved) {
        text = "The lists were not saved.\n" + text;
        _undo.lists.reset();
    }
    _exchanges.push_back({result.reply.heard, exchangeText(result.reply)});
    if (_exchanges.size() > MaximumExchanges) {
        _exchanges.erase(_exchanges.begin());
    }
    _answered_at = _used_at;
    _retry       = false;
    audio::play_ui_sfx(result.notSaved ? audio::UiSfx::Boundary : audio::UiSfx::Confirm);
    showText(Page::Reply, result.reply.heard.empty() ? "Assistant" : result.reply.heard, text,
             _undo.empty() ? "Hold OK to speak" : "PREV to undo");
}

std::string AppAssistant::apply(const Command& command)
{
    using Kind = Command::Kind;
    if (command.kind == Kind::Answer) {
        return command.text;
    }
    if (command.kind == Kind::ShowWeather) {
        return "The forecast is in Weather.";
    }
    auto& service = alarms::service();
    if (command.kind == Kind::StartTimer) {
        const std::string name = command.text.empty() ? alarms::TimerKinds[0].name : command.text;
        const auto id =
            service.timers().start(name, static_cast<std::uint32_t>(command.minutes) * MinuteMs, GetHAL().millis());
        if (!id) {
            return "Too many timers. Clear one in Alarm & Timer.";
        }
        _undo.timers.push_back(*id);
        return name + ": " + std::to_string(command.minutes) + " min";
    }
    if (pet::secondsNow(-1) < 0) {
        return "Set the clock first, in Settings.";
    }
    const bool reminder = command.kind == Kind::SetReminder;
    alarms::Saved saved = service.saved();
    if (reminder ? !alarms::canAddReminder(saved) : !alarms::canAddAlarm(saved)) {
        return reminder ? "Too many reminders. Delete one in Alarm & Timer."
                        : "Too many alarms. Delete one in Alarm & Timer.";
    }
    const alarms::Alarm alarm{command.hour, command.minute, command.repeat,
                              true,         alarms::NoNote, reminder ? command.text : std::string()};
    saved.alarms.push_back(alarm);
    if (!service.save(saved)) {
        return "The alarm was not saved.";
    }
    _undo.alarms.push_back(alarm);
    const std::string time =
        alarms::timeText(alarm.hour, alarm.minute) +
        (alarm.repeat == alarms::Repeat::Once ? std::string() : std::string(", ") + repeatName(alarm.repeat));
    return reminder ? "Reminder at " + time + ":\n" + alarm.text : "Alarm at " + time;
}

/* ---------------------------------- Reply --------------------------------- */

void AppAssistant::showProblem(const char* problem, bool retry)
{
    _undo  = {};
    _retry = retry && _clip != nullptr;
    audio::play_ui_sfx(audio::UiSfx::Boundary);
    showText(Page::Reply, "Assistant", problem, _retry ? "NEXT to send again" : "Hold OK to speak");
}

void AppAssistant::updateReply(std::uint32_t now, input::KeyEvent event)
{
    updateConnection();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        _clip.reset();
        show(Page::Talk);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        startListening();
        return;
    }
    if (event == input::KeyEvent::Previous && !_undo.empty() && _text->atTop()) {
        undo();
        return;
    }
    if (event == input::KeyEvent::Next && _retry) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startWaiting();
        return;
    }
    _text->handleInput(event);
    if (::view::getToastManager().update(now)) {
        _text->redraw();
    }
    _text->update(now);
}

void AppAssistant::undo()
{
    auto& service = alarms::service();
    for (const int id : _undo.timers) {
        service.timers().remove(id);
    }
    if (!_undo.alarms.empty()) {
        alarms::Saved saved = service.saved();
        for (const auto& alarm : _undo.alarms) {
            // It may have rung meanwhile.
            const auto found = std::find(saved.alarms.rbegin(), saved.alarms.rend(), alarm);
            if (found != saved.alarms.rend()) {
                saved.alarms.erase(std::next(found).base());
            }
        }
        service.save(saved);
    }
    if (_undo.lists) {
        _worker.post([before = *_undo.lists]() { return lists::save(before); },
                     [](bool saved) {
                         if (!saved) {
                             ::view::pop_a_toast("Not undone", ::view::ToastType::Error);
                         }
                     });
    }
    _undo = {};
    if (!_exchanges.empty()) {
        _exchanges.back().reply = "(undone by the user)";
    }
    audio::play_ui_sfx(audio::UiSfx::Back);
    show(Page::Talk);
    ::view::pop_a_toast("Undone", ::view::ToastType::Success);
}

/* --------------------------------- Options -------------------------------- */

void AppAssistant::refreshOptions()
{
    _list->setHeader("Assistant", false);
    std::vector<::view::ListRow> rows;
    rows.push_back({"Key and model", _account.key.empty() ? "Write them with a phone" : _account.model, -1});
    rows.push_back({"What is sent", "To Gemini, by Google", -1});
    if (!_account.key.empty()) {
        rows.push_back(
            {_confirming ? "Forget it?" : "Forget the key", _confirming ? "OK again to forget" : "On this device", -1});
    }
    _list->setRows(std::move(rows));
}

void AppAssistant::updateOptions(std::uint32_t now, input::KeyEvent event)
{
    updateConnection();
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        show(Page::Talk);
        return;
    }
    if (event == input::KeyEvent::OkPressed) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        if (_list->selected() == AccountRow) {
            startEditing();
            return;
        }
        if (_list->selected() == PrivacyRow) {
            show(Page::Consent);
            return;
        }
        if (std::exchange(_confirming, true)) {
            const bool saved = GetHAL().saveAppText(KeyKey, "");
            if (saved) {
                _account.key.clear();
                _connection.stop();
            }
            show(Page::Talk);
            ::view::pop_a_toast(saved ? "Forgotten" : "Not saved",
                                saved ? ::view::ToastType::Success : ::view::ToastType::Error);
            return;
        }
        refreshOptions();
    } else if (_list->handleInput(event)) {
        _confirming = false;
        refreshOptions();
    }
    if (::view::getToastManager().update(now)) {
        _list->redraw();
    }
    _list->update(now);
}

/* ---------------------------------- Edit ---------------------------------- */

void AppAssistant::startEditing()
{
    show(Page::Edit);
    _address.clear();
    _received.reset();
    _connection.start();
}

void AppAssistant::stopEditing()
{
    GetHAL().stopWebForm();
    _received.reset();
    _address.clear();
    show(Page::Talk);
}

void AppAssistant::updateEditing(std::uint32_t now, input::KeyEvent event)
{
    using State = common::Connection::State;
    if (event == input::KeyEvent::Home) {
        audio::play_ui_sfx(audio::UiSfx::Back);
        stopEditing();
        return;
    }
    const State before = _connection.state();
    const State state  = _connection.update();
    const bool stopped = state == State::Failed || state == State::NotSetUp;
    if (state != before) {
        _dirty = true;
        if (state == State::Failed) {
            GetHAL().stopWebForm();
            _address.clear();
        }
    }
    if (event == input::KeyEvent::OkPressed && stopped) {
        audio::play_ui_sfx(audio::UiSfx::Confirm);
        startEditing();
        return;
    }
    if (state == State::Connected && _address.empty()) {
        // The address arrives shortly after the connection.
        auto received = std::make_shared<Received>();
        _address = GetHAL().startWebForm(formPage(_account), [received, account = _account](const std::string& body) {
            Account changed = account;
            std::string problem;
            if (applyForm(body, changed, problem)) {
                std::lock_guard<std::mutex> lock(received->mutex);
                received->account = std::move(changed);
                received->ready   = true;
            }
            return answerPage(problem);
        });
        if (!_address.empty()) {
            _received = std::move(received);
            _dirty    = true;
        }
    }
    if (_received != nullptr) {
        std::unique_lock<std::mutex> lock(_received->mutex);
        if (_received->ready) {
            _account = _received->account;
            lock.unlock();
            const bool saved =
                GetHAL().saveAppText(KeyKey, _account.key) && GetHAL().saveAppText(ModelKey, _account.model);
            audio::play_ui_sfx(saved ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
            stopEditing();
            ::view::pop_a_toast(saved ? "Saved" : "Not saved",
                                saved ? ::view::ToastType::Success : ::view::ToastType::Error);
            return;
        }
    }
    if (::view::getToastManager().update(now) || std::exchange(_dirty, false)) {
        ::view::drawQrPage(Theme, _address, _address.empty() ? _connection.message() : "Scan to add your key",
                           _address.empty() ? (stopped ? "OK to retry" : "") : "Same Wi-Fi as this device");
        ::view::getToastManager().draw(GetHAL().gfxCanvas(), Theme.background);
        GetHAL().presentGfx();
    }
}
