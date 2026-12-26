/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "worker.h"

#include <hal/hal.h>
#include <utility>

namespace common {

void Worker::run(const std::shared_ptr<State>& state)
{
    while (true) {
        Job job;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->waiting.empty()) {
                state->running = false;
                return;
            }
            job = std::move(state->waiting.front());
            state->waiting.pop_front();
        }
        job.success = job.work();
        job.work    = nullptr;
        std::lock_guard<std::mutex> lock(state->mutex);
        state->finished.push_back(std::move(job));
    }
}

void Worker::post(Work work, Done done)
{
    ++_outstanding;
    {
        std::lock_guard<std::mutex> lock(_state->mutex);
        _state->waiting.push_back({std::move(work), std::move(done), _generation});
        if (std::exchange(_state->running, true)) {
            return;
        }
    }
    if (!GetHAL().runInBackground([state = _state]() { run(state); })) {
        // No memory for a task: slower, but nothing is lost.
        run(_state);
    }
}

void Worker::poll()
{
    std::deque<Job> finished;
    {
        std::lock_guard<std::mutex> lock(_state->mutex);
        finished.swap(_state->finished);
    }
    for (auto& job : finished) {
        if (job.generation != _generation) {
            continue;
        }
        --_outstanding;
        if (job.done) {
            job.done(job.success);
        }
    }
}

bool Worker::busy() const
{
    return _outstanding > 0;
}

void Worker::detach()
{
    ++_generation;
    _outstanding = 0;
}

}  // namespace common
