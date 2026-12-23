// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file delayed-task-runner.cpp
 * @brief Unit test: delayed runner honours priority order for ready tasks and coalesces same-key work.
 */
#include "lotus-delayed-task-runner.h"
#include "test-utils.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>

int main() {
    std::mutex                    mutex;
    std::condition_variable       cv;
    std::vector<int>              order;
    fcitx::LotusDelayedTaskRunner runner;

    const auto                    waitFor = [&](size_t count) {
        std::unique_lock lock(mutex);
        return cv.wait_for(lock, std::chrono::seconds(2), [&] { return order.size() >= count; });
    };

    runner.runAfter(
        50,
        [&] {
            std::scoped_lock lock(mutex);
            order.push_back(1);
            cv.notify_all();
        },
        2);
    runner.runAfter(
        50,
        [&] {
            std::scoped_lock lock(mutex);
            order.push_back(2);
            cv.notify_all();
        },
        1);
    runner.runAfter(
        50,
        [&] {
            std::scoped_lock lock(mutex);
            order.push_back(3);
            cv.notify_all();
        },
        0);
    check(waitFor(3), "run three delayed tasks", "3 completed", std::to_string(order.size()), "the worker must run every queued task");

    {
        std::scoped_lock       lock(mutex);
        const std::vector<int> expected{3, 2, 1};
        check(order == expected, "priority order", "3,2,1", "different order", "ready tasks must run lowest priority number first");
        order.clear();
    }

    runner.runAfter(
        20,
        [&] {
            std::scoped_lock lock(mutex);
            order.push_back(10);
            cv.notify_all();
        },
        0, 7);
    runner.runAfter(
        20,
        [&] {
            std::scoped_lock lock(mutex);
            order.push_back(11);
            cv.notify_all();
        },
        0, 7);
    check(waitFor(1), "run coalesced task", "1 completed", std::to_string(order.size()), "the replacement coalesced task must still run");
    {
        std::scoped_lock       lock(mutex);
        const std::vector<int> expected{11};
        check(order == expected, "coalesced task", "11 only", "stale task ran", "a newer task with the same coalesce key must replace the older one");
    }

    runner.cancelPendingTasks();
    return checkExitCode("delayed task runner: all checks passed");
}
