/*
 * SPDX-FileCopyrightText: 2026 fcitx5-lotus contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file lotus-injection-scheduler.h
 * @brief Echo-clocked scheduler for replacement injection work.
 *
 * Combines a BBR-style RTT/delivery-rate model, adaptive acknowledgement deadlines, full-jitter
 * retry backoff, single-flight transaction admission, a priority/deadline queue with coalescing
 * and an adaptive throttle for non-keystroke background work.
 */

#ifndef _LOTUS_INJECTION_SCHEDULER_H_
#define _LOTUS_INJECTION_SCHEDULER_H_

#include "common-export.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

namespace fcitx {

    /**
     * @brief Priority classes for deferred injection work.
     */
    enum class InjectionPriority : std::uint8_t {
        LiveKey     = 0, ///< Physical key handling; never delayed behind injected work.
        Echo        = 1, ///< Echo acknowledgement / state reconciliation.
        Replacement = 2, ///< Backspace + text burst for an input context.
        Background  = 3, ///< Preloads, batching and other optional work.
    };

    /**
     * @brief One queued injection task.
     */
    struct InjectionQueueItem {
        std::uint64_t         id          = 0;                              ///< FIFO tie-breaker; assigned when 0.
        std::uint64_t         coalesceKey = 0;                              ///< Non-zero: newer item replaces older same-key items.
        InjectionPriority     priority    = InjectionPriority::Replacement; ///< Scheduling priority.
        std::int64_t          readyAtMs   = 0;                              ///< Earliest dequeue time; 0 means now.
        std::int64_t          deadlineMs  = 0;                              ///< Virtual deadline for equal priorities; 0 = none.
        std::int64_t          enqueuedMs  = 0;                              ///< Enqueue timestamp used for sojourn accounting; 0 uses nowMs.
        std::function<void()> task;                                         ///< Work to run.
    };

    /**
     * @brief Echo-clocked injection scheduler.
     *
     * Main-thread safe by design: it only does arithmetic and queue manipulation, never sleeps.
     */
    class LOTUS_EXPORT LotusInjectionScheduler {
      public:
        explicit LotusInjectionScheduler(std::uint64_t seed = 0x9E3779B97F4A7C15ULL);

        /**
         * @brief Clears timing samples, transaction state and the queue.
         */
        void reset();

        /**
         * @brief Records that a burst of items was sent at the given time.
         * @param nowMs Monotonic milliseconds.
         * @param items Number of key events in the burst.
         */
        void noteSend(std::int64_t nowMs, std::size_t items = 1);

        /**
         * @brief Records echoes received from the client.
         * @param nowMs Monotonic milliseconds.
         * @param items Number of acknowledged key events.
         */
        void noteAck(std::int64_t nowMs, std::size_t items = 1);

        /**
         * @brief Records a missing echo / timeout and schedules a full-jitter backoff.
         * @param nowMs Monotonic milliseconds.
         */
        void noteTimeout(std::int64_t nowMs);

        /**
         * @brief Whether at least one echo sample has been observed.
         */
        [[nodiscard]] bool hasEvidence() const {
            return hasEvidence_;
        }

        /**
         * @brief Windowed minimum echo round-trip time in milliseconds.
         */
        [[nodiscard]] std::int64_t minRttMs() const {
            return minRttMs_;
        }

        /**
         * @brief Smoothed echo round-trip time in milliseconds.
         */
        [[nodiscard]] std::int64_t smoothedRttMs() const {
            return rttEwmaMs_;
        }

        /**
         * @brief Estimated echo delivery rate in items per second.
         */
        [[nodiscard]] double deliveryRatePerSec() const {
            return deliveryRate_;
        }

        /**
         * @brief BDP-derived congestion window in items.
         */
        [[nodiscard]] std::uint32_t congestionWindow() const;

        /**
         * @brief Pacing interval between consecutive items in milliseconds.
         */
        [[nodiscard]] std::int64_t pacingIntervalMs() const;

        /**
         * @brief Delay before sending the next item; non-zero only while the window is full.
         */
        [[nodiscard]] std::int64_t pacingDelayMs(std::int64_t nowMs) const;

        /**
         * @brief Adaptive extra slack added to a replacement acknowledgement deadline.
         */
        [[nodiscard]] std::int64_t ackSlackMs() const;

        /**
         * @brief Computes a replacement deadline from the current clock state.
         * @param nowMs Monotonic milliseconds.
         * @param remainingItems Number of items still expected to echo.
         * @param configuredIntervalMs Configured delay between injected keys.
         * @return Absolute deadline in monotonic milliseconds.
         */
        [[nodiscard]] std::int64_t deadlineFromNowMs(std::int64_t nowMs, std::size_t remainingItems, std::int64_t configuredIntervalMs) const;

        /**
         * @brief Remaining full-jitter backoff after a timeout.
         */
        [[nodiscard]] std::int64_t backoffRemainingMs(std::int64_t nowMs) const;

        /**
         * @brief Consecutive timeout count since the last echo.
         */
        [[nodiscard]] std::uint32_t timeoutCount() const {
            return timeoutCount_;
        }

        /**
         * @brief Starts a single-flight replacement transaction.
         * @param id Transaction identifier.
         * @param nowMs Monotonic milliseconds.
         * @return False when another transaction is already in flight.
         */
        bool beginTransaction(std::uint64_t id, std::int64_t nowMs);

        /**
         * @brief Ends the in-flight transaction.
         */
        void endTransaction();

        /**
         * @brief Whether a replacement transaction is currently in flight.
         */
        [[nodiscard]] bool transactionInFlight() const {
            return inFlightId_ != 0;
        }

        /**
         * @brief Identifier of the in-flight transaction, or 0.
         */
        [[nodiscard]] std::uint64_t transactionId() const {
            return inFlightId_;
        }

        /**
         * @brief Enqueues work, coalescing older entries with the same coalesce key.
         * @param item Item to enqueue.
         * @param nowMs Monotonic milliseconds.
         */
        void enqueue(InjectionQueueItem item, std::int64_t nowMs);

        /**
         * @brief Whether an item is ready at the given time.
         */
        [[nodiscard]] bool hasReady(std::int64_t nowMs) const;

        /**
         * @brief Takes the highest-priority ready item, earliest deadline first.
         * @param nowMs Monotonic milliseconds.
         * @return The selected item, or nullopt when nothing is ready.
         */
        [[nodiscard]] std::optional<InjectionQueueItem> takeReady(std::int64_t nowMs);

        /**
         * @brief Current queue depth.
         */
        [[nodiscard]] std::size_t queueDepth() const {
            return queue_.size();
        }

        /**
         * @brief Largest sojourn time observed for a dequeued item.
         */
        [[nodiscard]] std::int64_t maxSojournMs() const {
            return maxSojournMs_;
        }

        /**
         * @brief Number of older items replaced by coalescing.
         */
        [[nodiscard]] std::size_t coalescedCount() const {
            return coalescedCount_;
        }

        /**
         * @brief Number of dequeues whose sojourn exceeded the CoDel interval.
         */
        [[nodiscard]] std::size_t overloadCount() const {
            return overloadCount_;
        }

        /**
         * @brief Drops every queued item without touching timing samples.
         */
        void clearQueue();

        /**
         * @brief Adaptive throttling for non-keystroke background work.
         *
         * Rejects a fraction of requests when the recent failure ratio is high. Never called for
         * live keystrokes.
         *
         * @param nowMs Monotonic milliseconds.
         * @param success Whether the previous background operation succeeded.
         * @return True when the next background operation is admitted.
         */
        bool admitBackground(std::int64_t nowMs, bool success);

      private:
        struct SendEntry {
            std::int64_t sentMs = 0;
            std::size_t  items  = 0;
        };

        std::uint64_t                   nextRandom();
        double                          nextUnit();

        std::deque<SendEntry>           pendingSends_;
        std::size_t                     pendingItems_       = 0;
        bool                            hasEvidence_        = false;
        std::int64_t                    rttEwmaMs_          = 0;
        std::int64_t                    minRttMs_           = 0;
        std::int64_t                    minRttObservedAtMs_ = 0;
        std::int64_t                    lastAckAtMs_        = 0;
        std::int64_t                    ackWindowStartMs_   = -1;
        std::size_t                     ackWindowItems_     = 0;
        double                          deliveryRate_       = 0.0;
        std::uint32_t                   timeoutCount_       = 0;
        std::int64_t                    backoffUntilMs_     = 0;
        std::uint64_t                   randomState_        = 0;

        std::uint64_t                   inFlightId_  = 0;
        std::uint64_t                   nextQueueId_ = 1;
        std::vector<InjectionQueueItem> queue_;
        std::int64_t                    maxSojournMs_   = 0;
        std::size_t                     coalescedCount_ = 0;
        std::size_t                     overloadCount_  = 0;

        std::int64_t                    throttleWindowStartMs_ = -1;
        std::size_t                     throttleRequests_      = 0;
        std::size_t                     throttleAccepts_       = 0;
    };

} // namespace fcitx

#endif // _LOTUS_INJECTION_SCHEDULER_H_
