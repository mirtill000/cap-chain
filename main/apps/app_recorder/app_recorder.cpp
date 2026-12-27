/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_recorder.h"

#include <apps/app_alarms/alarm_service.h>
#include <apps/app_alarms/note_sound.h>
#include <apps/common/audio/audio.h>
#include <apps/common/screen_off/screen_off.h>
#include <apps/common/toast/toast.h>
#include <array>
#include <assets/assets.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <string_view>

namespace {

constexpr std::string_view Tag                       = "Recorder";
constexpr std::uint32_t LongPressMs                  = 450;
constexpr std::uint32_t MinimumRecordingWindowTimeMs = 1000;
constexpr std::uint32_t MinimumPlaybackWindowTimeMs  = 2500;
constexpr std::uint32_t MaximumRecordingMs           = RecorderMaxSeconds * 1000U;
static_assert(recorder::SlotCount == RecorderSlotCount && recorder::SlotCount == alarms::MaximumNotes);

// The colors of this app for the page of the alarms.
constexpr ::view::ListTheme ReminderTheme = {
    .background = 0xE3E5FF,
    .surface    = 0xF8F8FF,
    .text       = 0x4B4F86,
    .secondary  = 0x6B6FA2,
    .accent     = 0x696DA6,
    .track      = 0xCFD2FF,
};

}  // namespace

AppRecorder::AppRecorder()
{
    auto& app_info    = setAppInfo();
    app_info.name     = "Quick Notes";
    app_info.icon     = const_cast<gfx_image_dsc_t*>(&image_app_recorder);
    app_info.userData = &_theme_color;
}

void AppRecorder::onCreate()
{
    mclog::tagInfo(Tag, "on create");
}

void AppRecorder::onOpen()
{
    mclog::tagInfo(Tag, "on open");
    auto& hal = GetHAL();
    if (!hal.setDisplayRenderer(DisplayRenderer::Gfx)) {
        mclog::tagError(Tag, "failed to activate GFX renderer");
        close();
        return;
    }
    if (!hal.beginRecorder()) {
        mclog::tagError(Tag, "failed to initialize recorder HAL");
        close();
        return;
    }

    _pressed_slot            = NoSlot;
    _recording_slot          = NoSlot;
    _playing_slot            = NoSlot;
    _pressed_at              = 0;
    _recording_started_at    = 0;
    _recording_closes_at     = 0;
    _playback_closes_at      = 0;
    _long_press_consumed     = false;
    _recording_close_pending = false;
    _playback_finished       = false;
    _view                    = std::make_unique<recorder::RecorderView>();
    _view->init();
    for (std::size_t slot = 0; slot < _recorded.size(); ++slot) {
        _recorded[slot] = hal.hasRecorderClip(slot);
        _view->setSlotRecorded(slot, _recorded[slot]);
    }
    showReminders();
}

void AppRecorder::onRunning()
{
    auto& hal               = GetHAL();
    const std::uint32_t now = hal.millis();
    _worker.poll();
    if (_editor) {
        updateReminder();
        return;
    }
    // One may have rung meanwhile.
    showReminders();
    hal.updateButtonStates();

    if (_view != nullptr && _view->exiting()) {
        _view->update(now);
        if (_view->exitFinished()) close();
        return;
    }

    if (hal.btnPwr.wasPressed() && _recording_slot == NoSlot) {
        if (_view != nullptr && _view->operation() == recorder::OperationKind::Playing) {
            audio::play_ui_sfx(audio::UiSfx::Back);
            if (_playing_slot != NoSlot) {
                stopPlayback();
            } else {
                _view->closeOperation();
            }
            return;
        }
        audio::play_ui_sfx(audio::UiSfx::Back);
        if (_view != nullptr) {
            _view->beginExit();
            _view->update(now);
        } else {
            close();
        }
        return;
    }

    if (_recording_slot != NoSlot) {
        screen_off::stayOn();
        alarms::service().hold();
        const auto result = hal.pollRecorderCapture();
        if (result == RecorderCaptureResult::Failed) {
            failRecording();
        } else if (result == RecorderCaptureResult::Complete || hal.btnPwr.wasPressed() ||
                   buttonForSlot(_recording_slot).wasReleased() || now - _recording_started_at >= MaximumRecordingMs) {
            finishRecording();
        } else if (_view != nullptr) {
            _view->setWaveform(hal.getRecorderWaveform());
        }
    } else if (_recording_close_pending) {
        if (static_cast<std::int32_t>(now - _recording_closes_at) >= 0) {
            _recording_close_pending = false;
            _recording_closes_at     = 0;
            if (_view != nullptr) {
                _view->closeOperation();
            }
        }
    } else if (_playing_slot != NoSlot && hal.btnA.wasPressed()) {
        editReminder(_playing_slot);
        return;
    } else if (_playing_slot != NoSlot) {
        if (!_playback_finished) {
            const RecorderPlaybackResult result = hal.pollRecorderPlayback();
            if (result == RecorderPlaybackResult::Finished) {
                _playback_finished = true;
            } else if (result == RecorderPlaybackResult::Failed) {
                mclog::tagError(Tag, "playback failed");
                stopPlayback();
            } else if (_view != nullptr) {
                _view->setWaveform(hal.getRecorderWaveform());
            }
        }
        if (_playing_slot != NoSlot && _playback_finished &&
            static_cast<std::int32_t>(now - _playback_closes_at) >= 0) {
            stopPlayback();
        }
    } else if (_view != nullptr && _view->operation() == recorder::OperationKind::None) {
        updateButtonGestures(now);
    }

    if (_view != nullptr) {
        _view->update(now);
    }
}

void AppRecorder::onClose()
{
    mclog::tagInfo(Tag, "on close");
    _editor.reset();
    // What is being saved goes on.
    _worker.detach();
    auto& hal = GetHAL();
    hal.cancelRecorderCapture();
    hal.stopRecorderPlayback();
    hal.endRecorder();
    _pressed_slot            = NoSlot;
    _recording_slot          = NoSlot;
    _playing_slot            = NoSlot;
    _pressed_at              = 0;
    _recording_started_at    = 0;
    _recording_closes_at     = 0;
    _playback_closes_at      = 0;
    _long_press_consumed     = false;
    _recording_close_pending = false;
    _playback_finished       = false;
    _view.reset();
}

void AppRecorder::editReminder(std::size_t slot)
{
    audio::play_ui_sfx(audio::UiSfx::Confirm);
    stopPlayback();
    const int note      = static_cast<int>(slot);
    const auto* current = alarms::reminderOf(alarms::service().saved(), note);
    alarms::Alarm reminder;
    if (current != nullptr) {
        reminder = *current;
    } else {
        // In about an hour.
        DateTime time;
        const int minutes = GetHAL().getDateTime(time) ? time.hour * 60 + time.minute + 60 : 12 * 60;
        reminder.hour     = minutes / 60 % 24;
        reminder.minute   = minutes % 60 / 5 * 5;
        reminder.note     = note;
    }
    _edited_slot = slot;
    _editor.emplace(reminder, current == nullptr, ReminderTheme);
    _key_manager = {};
}

void AppRecorder::updateReminder()
{
    using Result      = alarms::AlarmEditor::Result;
    const auto result = _editor->update(_key_manager.update());
    if (result == Result::Editing) {
        return;
    }
    if (result != Result::Unchanged) {
        auto saved = alarms::service().saved();
        alarms::setReminder(saved, static_cast<int>(_edited_slot),
                            result == Result::Deleted ? std::nullopt : std::optional(_editor->alarm()));
        DateTime time;
        if (!alarms::service().save(saved)) {
            ::view::pop_a_toast("Reminder was not saved", ::view::ToastType::Error);
        } else if (result == Result::Saved) {
            saveSound(_edited_slot);
            if (!GetHAL().getDateTime(time)) {
                ::view::pop_a_toast("Set the clock in Settings", ::view::ToastType::Warning);
            }
        }
    }
    _editor.reset();
    showReminders();
    _view->redraw();
}

void AppRecorder::saveSound(std::size_t slot)
{
    if (!_recorded[slot]) {
        return;
    }
    _worker.post([note = static_cast<int>(slot),
                  rate = GetHAL().getAudioSampleRate()]() { return alarms::saveNote(note, rate); },
                 [](bool saved) {
                     if (!saved) {
                         ::view::pop_a_toast("Note was not saved", ::view::ToastType::Error);
                     }
                 });
}

void AppRecorder::showReminders()
{
    if (_view == nullptr) {
        return;
    }
    for (std::size_t slot = 0; slot < recorder::SlotCount; ++slot) {
        const auto* reminder = alarms::reminderOf(alarms::service().saved(), static_cast<int>(slot));
        _view->setReminder(slot, reminder == nullptr ? "" : alarms::timeText(reminder->hour, reminder->minute));
    }
}

void AppRecorder::updateButtonGestures(std::uint32_t currentTime)
{
    if (_view == nullptr) {
        return;
    }

    if (_pressed_slot == NoSlot) {
        for (std::size_t slot = 0; slot < recorder::SlotCount; ++slot) {
            if (buttonForSlot(slot).wasPressed()) {
                _pressed_slot        = slot;
                _pressed_at          = currentTime;
                _long_press_consumed = false;
                _view->setPressedSlot(static_cast<int>(slot));
                break;
            }
        }
        return;
    }

    Button& button = buttonForSlot(_pressed_slot);
    if (button.isPressed() && !_long_press_consumed && currentTime - _pressed_at >= LongPressMs) {
        _long_press_consumed = true;
        startRecording(_pressed_slot);
        return;
    }

    if (button.wasReleased()) {
        const std::size_t released_slot = _pressed_slot;
        _pressed_slot                   = NoSlot;
        _view->setPressedSlot(-1);
        if (!_long_press_consumed) {
            if (!_recorded[released_slot] &&
                alarms::reminderOf(alarms::service().saved(), static_cast<int>(released_slot)) != nullptr) {
                // The device was off: only the reminder still has the note.
                editReminder(released_slot);
                return;
            }
            startPlayback(released_slot, currentTime);
        }
    }
}

void AppRecorder::startRecording(std::size_t slot)
{
    if (_view == nullptr || slot >= _recorded.size()) {
        return;
    }
    if (!GetHAL().startRecorderCapture(slot)) {
        ::view::pop_a_toast("Microphone unavailable", ::view::ToastType::Error);
        _view->setPressedSlot(-1);
        _view->redraw();
        return;
    }

    _recording_slot          = slot;
    _recording_started_at    = GetHAL().millis();
    _recording_closes_at     = _recording_started_at + MinimumRecordingWindowTimeMs;
    _recording_close_pending = false;
    _view->setWaveform({});
    _view->showOperation(slot, recorder::OperationKind::Recording);
}

void AppRecorder::finishRecording()
{
    if (_recording_slot == NoSlot) {
        return;
    }
    const std::size_t slot  = _recording_slot;
    const bool saved        = GetHAL().finishRecorderCapture();
    const std::uint32_t now = GetHAL().millis();
    _recorded[slot]         = GetHAL().hasRecorderClip(slot);
    _recording_slot         = NoSlot;
    _pressed_slot           = NoSlot;
    _pressed_at             = 0;
    _long_press_consumed    = false;
    _recording_started_at   = 0;
    if (_view != nullptr) {
        _view->setPressedSlot(-1);
        _view->setSlotRecorded(slot, _recorded[slot]);
        if (static_cast<std::int32_t>(now - _recording_closes_at) >= 0) {
            _recording_closes_at = 0;
            _view->closeOperation();
        } else {
            _recording_close_pending = true;
        }
    }
    if (saved && alarms::reminderOf(alarms::service().saved(), static_cast<int>(slot)) != nullptr) {
        saveSound(slot);
    }
    if (!saved) {
        ::view::pop_a_toast("Recording was not saved", ::view::ToastType::Error);
    }
}

void AppRecorder::failRecording()
{
    if (_recording_slot == NoSlot) {
        return;
    }
    const std::size_t slot = _recording_slot;
    GetHAL().cancelRecorderCapture();
    const std::uint32_t now = GetHAL().millis();
    _recorded[slot]         = GetHAL().hasRecorderClip(slot);
    _recording_slot         = NoSlot;
    _pressed_slot           = NoSlot;
    _pressed_at             = 0;
    _long_press_consumed    = false;
    _recording_started_at   = 0;
    if (_view != nullptr) {
        _view->setPressedSlot(-1);
        _view->setSlotRecorded(slot, _recorded[slot]);
        if (static_cast<std::int32_t>(now - _recording_closes_at) >= 0) {
            _recording_closes_at = 0;
            _view->closeOperation();
        } else {
            _recording_close_pending = true;
        }
    }
    ::view::pop_a_toast("Recording failed", ::view::ToastType::Error);
}

void AppRecorder::startPlayback(std::size_t slot, std::uint32_t currentTime)
{
    if (_view == nullptr || slot >= _recorded.size()) {
        return;
    }
    if (!_recorded[slot]) {
        audio::play_ui_sfx(audio::UiSfx::Boundary);
        return;
    }
    if (!GetHAL().startRecorderPlayback(slot)) {
        mclog::tagError(Tag, "failed to start slot {} playback", slot + 1);
        return;
    }

    _playing_slot       = slot;
    _playback_finished  = false;
    _playback_closes_at = currentTime + MinimumPlaybackWindowTimeMs;
    _view->setWaveform({});
    _view->showOperation(slot, recorder::OperationKind::Playing);
}

void AppRecorder::stopPlayback()
{
    GetHAL().stopRecorderPlayback();
    _playing_slot      = NoSlot;
    _playback_finished = false;
    if (_view != nullptr) {
        _view->setWaveform({});
        _view->closeOperation();
    }
}

Button& AppRecorder::buttonForSlot(std::size_t slot)
{
    if (slot == 0) {
        return GetHAL().btnA;
    }
    if (slot == 1) {
        return GetHAL().btnB;
    }
    return GetHAL().btnC;
}
