/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "macro_runner.h"

#include <algorithm>
#include <apps/common/audio/audio.h>
#include <hal/hal.h>
#include <memory>
#include <utility>

namespace launcher {

void MacroRunner::start(const std::string& name)
{
    stop();
    _state     = State::Loading;
    _changed   = true;
    auto steps = std::make_shared<std::vector<remotes::Step>>();
    _worker.post(
        [name, steps]() {
            remotes::Book book;
            remotes::loadBook(book);
            const auto macro = std::find_if(book.macros.begin(), book.macros.end(),
                                            [&name](const auto& item) { return item.name == name; });
            if (macro != book.macros.end()) {
                *steps = macro->steps;
            }
            return !steps->empty();
        },
        [this, steps](bool found) {
            if (!found) {
                finish(State::Missing);
                return;
            }
            _infrared_on = true;
            if (!GetHAL().setIrPowerEnabled(true) || !GetHAL().beginIrRaw()) {
                finish(State::Failed);
                return;
            }
            _count   = steps->size();
            _state   = State::Playing;
            _changed = true;
            _player.start(std::move(*steps), GetHAL().millis());
        });
}

void MacroRunner::finish(State state)
{
    stop();
    _state   = state;
    _changed = true;
    audio::play_ui_sfx(state == State::Sent ? audio::UiSfx::Confirm : audio::UiSfx::Boundary);
}

void MacroRunner::stop()
{
    _worker.detach();
    _player.stop();
    if (std::exchange(_infrared_on, false)) {
        GetHAL().endIrRaw();
        GetHAL().setIrPowerEnabled(false);
    }
    _state = State::Idle;
}

bool MacroRunner::update(std::uint32_t now)
{
    _worker.poll();
    switch (_player.update(now)) {
        case remotes::MacroPlayer::Event::Step:
            _changed = true;
            break;
        case remotes::MacroPlayer::Event::Finished:
            finish(State::Sent);
            break;
        case remotes::MacroPlayer::Event::Failed:
            finish(State::Failed);
            break;
        default:
            break;
    }
    return std::exchange(_changed, false);
}

float MacroRunner::progress() const
{
    if (_state != State::Playing || _count == 0) {
        return 0.0F;
    }
    return static_cast<float>(_player.index() + 1) / static_cast<float>(_count);
}

std::string MacroRunner::text() const
{
    switch (_state) {
        case State::Playing:
            return std::to_string(_player.index() + 1) + " of " + std::to_string(_count);
        case State::Sent:
            return "Sent";
        case State::Missing:
            return "Not found";
        case State::Failed:
            return "Not sent";
        case State::Loading:
            return "Sending...";
        default:
            return {};
    }
}

}  // namespace launcher
