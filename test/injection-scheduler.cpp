// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file injection-scheduler.cpp
 * @brief Unit test: echo-clock RTT/rate model, pacing, adaptive deadlines, backoff,
 *        single-flight admission, priority/CoDel queue and background throttling.
 */
#include "lotus-injection-scheduler.h"
#include "test-utils.h"

#include <cstdint>
#include <string>

namespace {
    fcitx::InjectionQueueItem makeItem(std::uint64_t id, fcitx::InjectionPriority priority, std::int64_t deadline = 0, std::uint64_t coalesceKey = 0) {
        return {
            .id          = id,
            .coalesceKey = coalesceKey,
            .priority    = priority,
            .deadlineMs  = deadline,
            .enqueuedMs  = 1,
            .task        = {},
        };
    }
} // namespace

int main() {
    // Fresh scheduler: conservative defaults until the first echo proves the path works.
    {
        fcitx::LotusInjectionScheduler scheduler;
        check(!scheduler.hasEvidence(), "fresh evidence", "none", "present", "a new scheduler must not invent RTT samples");
        check(scheduler.congestionWindow() == 1, "fresh cwnd", "1", std::to_string(scheduler.congestionWindow()), "without evidence only one item may be in flight");
        check(scheduler.ackSlackMs() == 400, "fresh ack slack", "400", std::to_string(scheduler.ackSlackMs()), "the legacy 400 ms slack must remain the fallback");
        check(scheduler.pacingDelayMs(1000) == 0, "fresh pacing", "0", std::to_string(scheduler.pacingDelayMs(1000)), "no pacing delay without a measured rate");
        check(scheduler.deadlineFromNowMs(1000, 3, 25) == 1000 + (3 * 25) + 400, "fresh deadline", "1000+3*25+400", std::to_string(scheduler.deadlineFromNowMs(1000, 3, 25)),
              "the deadline must keep the configured interval plus the default slack");
    }

    // Slow echoes: RTT and delivery rate widen the ack slack, cap the window and pace the next send.
    {
        fcitx::LotusInjectionScheduler scheduler;
        scheduler.noteSend(0, 20);
        scheduler.noteAck(200, 1);
        scheduler.noteAck(250, 1);
        check(scheduler.hasEvidence(), "slow echo evidence", "present", "none", "the first echo must seed the RTT model");
        check(scheduler.minRttMs() == 200, "min RTT", "200", std::to_string(scheduler.minRttMs()), "the windowed minimum must keep the lowest observed RTT");
        check(scheduler.smoothedRttMs() > 200 && scheduler.smoothedRttMs() < 250, "smoothed RTT", "between 200 and 250", std::to_string(scheduler.smoothedRttMs()),
              "the EWMA must smooth the new 250 ms sample");
        check(scheduler.deliveryRatePerSec() == 40.0, "delivery rate", "40", std::to_string(scheduler.deliveryRatePerSec()), "2 echoed items over 50 ms must estimate 40 items/s");
        check(scheduler.congestionWindow() == 8, "cwnd from BDP", "8", std::to_string(scheduler.congestionWindow()), "40 items/s over 200 ms RTT is a BDP of 8 items");
        check(scheduler.pacingIntervalMs() == 25, "pacing interval", "25", std::to_string(scheduler.pacingIntervalMs()), "one item every 25 ms matches the 40 items/s rate");
        check(scheduler.pacingDelayMs(300) == 25, "pacing delay while window full", "25", std::to_string(scheduler.pacingDelayMs(300)),
              "18 pending items exceed cwnd 8, so the next item must wait one pacing interval");
        check(scheduler.ackSlackMs() > 400, "slow ack slack", ">400", std::to_string(scheduler.ackSlackMs()), "slow echoes must widen the deadline slack");
        const std::int64_t deadline = scheduler.deadlineFromNowMs(1000, 3, 10);
        check(deadline == 1000 + (3 * 25) + scheduler.ackSlackMs(), "adaptive deadline", "now + 3*max(interval, pace) + slack", std::to_string(deadline),
              "the deadline must include the adaptive slack and pacing interval");
    }

    // Fast echoes drain the window and do not impose a pacing delay when idle.
    {
        fcitx::LotusInjectionScheduler scheduler;
        scheduler.noteSend(0, 10);
        for (std::int64_t i = 0; i < 10; ++i) {
            scheduler.noteAck(10 + i, 1);
        }
        check(scheduler.congestionWindow() >= 1, "fast cwnd", ">=1", std::to_string(scheduler.congestionWindow()), "the window must never fall below one item");
        check(scheduler.pacingDelayMs(100) == 0, "idle pacing", "0", std::to_string(scheduler.pacingDelayMs(100)), "a drained window has nothing to pace");
        check(scheduler.ackSlackMs() == 400, "fast ack slack", "400", std::to_string(scheduler.ackSlackMs()), "fast echoes must keep the minimum slack");
    }

    // Full-jitter timeout backoff grows with consecutive misses and resets on echo.
    {
        fcitx::LotusInjectionScheduler scheduler;
        scheduler.noteTimeout(1000);
        check(scheduler.timeoutCount() == 1, "first timeout", "1", std::to_string(scheduler.timeoutCount()), "timeouts must be counted");
        check(scheduler.backoffRemainingMs(1000) >= 0 && scheduler.backoffRemainingMs(1000) <= 20, "first backoff", "[0,20]", std::to_string(scheduler.backoffRemainingMs(1000)),
              "full jitter must spread the first retry inside the base window");
        for (int i = 0; i < 6; ++i) {
            scheduler.noteTimeout(2000 + i);
        }
        check(scheduler.timeoutCount() == 7, "consecutive timeouts", "7", std::to_string(scheduler.timeoutCount()), "each miss must advance the attempt count");
        check(scheduler.backoffRemainingMs(2005) <= 250, "backoff cap", "<=250", std::to_string(scheduler.backoffRemainingMs(2005)),
              "the jittered backoff must stay under the cap");
        scheduler.noteSend(3000, 1);
        scheduler.noteAck(3001, 1);
        check(scheduler.timeoutCount() == 0 && scheduler.backoffRemainingMs(3001) == 0, "ack resets backoff", "0/0",
              std::to_string(scheduler.timeoutCount()) + "/" + std::to_string(scheduler.backoffRemainingMs(3001)), "an echo must clear the timeout streak");
    }

    // Single-flight transaction admission.
    {
        fcitx::LotusInjectionScheduler scheduler;
        check(scheduler.beginTransaction(7, 0), "begin first transaction", "accepted", "rejected", "the first transaction must start");
        check(!scheduler.beginTransaction(8, 0), "reject concurrent transaction", "rejected", "accepted", "a second transaction must not overlap the in-flight one");
        check(scheduler.transactionId() == 7, "transaction id", "7", std::to_string(scheduler.transactionId()), "the in-flight id must be preserved");
        scheduler.endTransaction();
        check(scheduler.beginTransaction(8, 1), "begin after end", "accepted", "rejected", "a new transaction may start after the previous finishes");
    }

    // Priority, deadline order, coalescing, readiness and CoDel sojourn accounting.
    {
        fcitx::LotusInjectionScheduler scheduler;
        scheduler.enqueue(makeItem(1, fcitx::InjectionPriority::Background), 0);
        scheduler.enqueue(makeItem(2, fcitx::InjectionPriority::Replacement, 500), 0);
        scheduler.enqueue(makeItem(3, fcitx::InjectionPriority::Replacement, 300), 0);
        scheduler.enqueue(makeItem(4, fcitx::InjectionPriority::Echo), 0);
        scheduler.enqueue(makeItem(5, fcitx::InjectionPriority::LiveKey), 0);
        check(scheduler.queueDepth() == 5, "queue depth", "5", std::to_string(scheduler.queueDepth()), "all distinct priorities must be queued");
        auto first = scheduler.takeReady(0);
        check(first && first->id == 5, "live key first", "5", first ? std::to_string(first->id) : "none", "live input must preempt injected work");
        auto second = scheduler.takeReady(0);
        check(second && second->id == 4, "echo second", "4", second ? std::to_string(second->id) : "none", "echo reconciliation must run before replacements");
        auto third = scheduler.takeReady(0);
        check(third && third->id == 3, "earliest deadline third", "3", third ? std::to_string(third->id) : "none", "equal priorities must be ordered by virtual deadline");
        auto fourth = scheduler.takeReady(0);
        check(fourth && fourth->id == 2, "later deadline fourth", "2", fourth ? std::to_string(fourth->id) : "none", "later deadlines must run afterwards");
        auto fifth = scheduler.takeReady(0);
        check(fifth && fifth->id == 1, "background last", "1", fifth ? std::to_string(fifth->id) : "none", "background work must run after user-visible work");

        fcitx::InjectionQueueItem future = makeItem(10, fcitx::InjectionPriority::Replacement);
        future.readyAtMs                 = 50;
        scheduler.enqueue(future, 0);
        check(!scheduler.hasReady(49), "future item not ready", "false", "true", "a delayed item must not be dequeued early");
        check(scheduler.hasReady(50), "future item ready", "true", "false", "the item must become ready at its readyAt time");

        scheduler.enqueue(makeItem(20, fcitx::InjectionPriority::Replacement, 0, 99), 0);
        scheduler.enqueue(makeItem(21, fcitx::InjectionPriority::Replacement, 0, 99), 0);
        check(scheduler.queueDepth() == 2, "coalesced depth", "2", std::to_string(scheduler.queueDepth()), "the newer same-key item must replace the older one");
        check(scheduler.coalescedCount() == 1, "coalesced count", "1", std::to_string(scheduler.coalescedCount()), "the replaced entry must be counted");

        scheduler.clearQueue();
        scheduler.enqueue(makeItem(30, fcitx::InjectionPriority::Replacement), 0);
        auto late = scheduler.takeReady(150);
        check(late && late->id == 30, "take late item", "30", late ? std::to_string(late->id) : "none", "the queued item must still be returned when delayed");
        check(scheduler.maxSojournMs() == 149, "max sojourn", "149", std::to_string(scheduler.maxSojournMs()), "sojourn time must track how long work waited");
        check(scheduler.overloadCount() == 1, "codel overload", "1", std::to_string(scheduler.overloadCount()), "waiting beyond the CoDel interval must be counted as overload");
    }

    // Background admission throttles failures but admits healthy work.
    {
        fcitx::LotusInjectionScheduler scheduler;
        bool                           allHealthyAdmitted = true;
        for (int i = 0; i < 20; ++i) {
            allHealthyAdmitted = allHealthyAdmitted && scheduler.admitBackground(1000 + i, true);
        }
        check(allHealthyAdmitted, "healthy background admitted", "all", "rejected", "background work must pass while recent calls succeed");
        std::size_t rejected = 0;
        for (int i = 0; i < 200; ++i) {
            if (!scheduler.admitBackground(5000 + i, false)) {
                ++rejected;
            }
        }
        check(rejected > 50, "failing background throttled", ">50 rejections", std::to_string(rejected), "high failure ratio must shed background work");
    }

    return checkExitCode("injection scheduler: all checks passed");
}
