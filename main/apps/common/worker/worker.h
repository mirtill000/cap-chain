/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <mutex>

namespace common {

// Runs jobs one at a time away from the main loop. Their results come back through
// poll(). Jobs already posted finish even when the owner is closed.
class Worker {
public:
    using Work = std::function<bool()>;
    using Done = std::function<void(bool success)>;

    Worker() : _state(std::make_shared<State>())
    {
    }

    void post(Work work, Done done = {});
    void poll();
    bool busy() const;
    // Forget the results of the jobs posted so far.
    void detach();

private:
    struct Job {
        Work work;
        Done done;
        unsigned generation = 0;
        bool success        = false;
    };

    struct State {
        std::mutex mutex;
        std::deque<Job> waiting;
        std::deque<Job> finished;
        bool running = false;
    };

    static void run(const std::shared_ptr<State>& state);

    std::shared_ptr<State> _state;
    unsigned _generation = 0;
    int _outstanding     = 0;
};

}  // namespace common
