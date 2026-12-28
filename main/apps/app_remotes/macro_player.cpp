/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "macro_player.h"

#include "clean_signal.h"

#include <hal/hal.h>
#include <memory>
#include <utility>

namespace {

// Of the last press, for the protocols that tell it from a button that is held.
bool toggle = false;

}  // namespace

namespace remotes {

void MacroPlayer::start(std::vector<Step> steps, std::uint32_t now, bool held)
{
    stop();
    _steps   = std::move(steps);
    _playing = true;
    _held    = held;
    _next    = now;
}

void MacroPlayer::stop()
{
    // A file still being read is ignored.
    ++_generation;
    _steps.clear();
    _index   = 0;
    _playing = false;
    _loading = false;
    _failed  = false;
}

MacroPlayer::Event MacroPlayer::update(std::uint32_t now)
{
    if (_failed) {
        stop();
        return Event::Failed;
    }
    if (!_playing || _loading || static_cast<std::int32_t>(now - _next) < 0) {
        return Event::None;
    }
    if (_index >= _steps.size()) {
        stop();
        return Event::Finished;
    }

    const Step step = _steps[_index];
    _loading        = true;
    // One signal at a time: a long macro would not fit in the internal memory.
    auto signal = std::make_shared<IrRawSignal>();
    if (!_held) {
        toggle = !toggle;
    }
    _worker.post(
        [signal, slot = step.slot, changed = toggle]() {
            if (!GetHAL().loadIrRawSignal(slot, *signal)) {
                return false;
            }
            *signal = withRequiredRepeats(cleanSignal(std::move(*signal), changed));
            return true;
        },
        [this, signal, wait = step.waitMs, generation = _generation](bool loaded) {
            if (generation != _generation) {
                return;
            }
            if (!loaded || !GetHAL().sendIrRaw(*signal)) {
                _failed = true;
                return;
            }
            _loading = false;
            _next    = GetHAL().millis() + wait;
            ++_index;
        });
    return Event::Step;
}

}  // namespace remotes
