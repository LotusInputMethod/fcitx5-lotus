/*
 * SPDX-FileCopyrightText: 2026 Zebra2711
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "lotus-delayed-task-runner.h"

#include <algorithm>
#include <utility>

namespace fcitx {

    LotusDelayedTaskRunner::~LotusDelayedTaskRunner() {
        cancelPendingTasks();
    }

    void LotusDelayedTaskRunner::runAfter(int delayMs, std::function<void()> task) {
        runAfter(delayMs, std::move(task), 0, 0);
    }

    void LotusDelayedTaskRunner::runAfter(int delayMs, std::function<void()> task, int priority, std::uint64_t coalesceKey) {
        if (!task) {
            return;
        }
        delayMs = std::max(delayMs, 0);
        {
            std::scoped_lock lock(workerMutex_);
            if (!worker_.joinable()) {
                workerStop_ = false;
                worker_     = std::thread(&LotusDelayedTaskRunner::workerLoop, this);
            }
            if (coalesceKey != 0) {
                std::erase_if(delayedTasks_, [coalesceKey](const DelayedTask& queued) { return queued.coalesceKey == coalesceKey; });
            }
            delayedTasks_.push_back({
                .due         = std::chrono::steady_clock::now() + std::chrono::milliseconds(delayMs),
                .generation  = taskGeneration_,
                .sequence    = nextSequence_++,
                .priority    = priority,
                .coalesceKey = coalesceKey,
                .task        = std::move(task),
            });
        }
        workerCv_.notify_one();
    }

    void LotusDelayedTaskRunner::cancelPendingTasks() {
        {
            std::scoped_lock lock(workerMutex_);
            ++taskGeneration_;
            delayedTasks_.clear();
            workerStop_ = true;
        }
        workerCv_.notify_all();
        if (worker_.joinable() && std::this_thread::get_id() != worker_.get_id()) {
            worker_.join();
        }
    }

    void LotusDelayedTaskRunner::workerLoop() {
        std::unique_lock<std::mutex> lock(workerMutex_);
        while (!workerStop_) {
            if (delayedTasks_.empty()) {
                workerCv_.wait(lock);
                continue;
            }
            const auto now      = std::chrono::steady_clock::now();
            auto       earliest = std::ranges::min_element(delayedTasks_, [](const DelayedTask& a, const DelayedTask& b) { return a.due < b.due; });
            auto       next     = delayedTasks_.end();
            // Tasks queued for the same deadline differ by a few microseconds; treat the next
            // millisecond as one ready batch so priority decides their order.
            const auto readyHorizon = now + std::chrono::milliseconds(1);
            for (auto it = delayedTasks_.begin(); it != delayedTasks_.end(); ++it) {
                if (it->due > readyHorizon) {
                    continue;
                }
                if (next == delayedTasks_.end() || it->priority < next->priority ||
                    (it->priority == next->priority && (it->due < next->due || (it->due == next->due && it->sequence < next->sequence)))) {
                    next = it;
                }
            }
            if (next == delayedTasks_.end()) {
                workerCv_.wait_until(lock, earliest->due);
                continue;
            }
            DelayedTask task = std::move(*next);
            delayedTasks_.erase(next);
            const bool current = task.generation == taskGeneration_;
            lock.unlock();
            if (current) {
                task.task();
            }
            lock.lock();
        }
    }

} // namespace fcitx
