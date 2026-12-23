/*
 * SPDX-FileCopyrightText: 2026 fcitx5-lotus contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "lotus-injection-scheduler.h"

#include <algorithm>
#include <cmath>

namespace fcitx {
    namespace {
        constexpr std::int64_t  kMinAckSlackMs     = 400;
        constexpr std::int64_t  kMaxAckSlackMs     = 2000;
        constexpr std::int64_t  kMaxPacingDelayMs  = 250;
        constexpr std::uint32_t kMaxCwnd           = 64;
        constexpr std::int64_t  kRttSampleWindowMs = 10000;
        constexpr std::int64_t  kRateWindowMs      = 10;
        constexpr std::size_t   kRateWindowItems   = 8;
        constexpr std::size_t   kMaxQueuedItems    = 128;
        constexpr std::int64_t  kCodelIntervalMs   = 100;
        constexpr std::int64_t  kBackoffBaseMs     = 20;
        constexpr std::int64_t  kBackoffCapMs      = 250;
        constexpr std::int64_t  kThrottleWindowMs  = 1000;
        constexpr double        kThrottleK         = 2.0;
        constexpr std::uint64_t kSeedGuard         = 0x9E3779B97F4A7C15ULL;
    } // namespace

    LotusInjectionScheduler::LotusInjectionScheduler(std::uint64_t seed) : randomState_(seed != 0 ? seed : kSeedGuard) {}

    void LotusInjectionScheduler::reset() {
        pendingSends_.clear();
        pendingItems_       = 0;
        hasEvidence_        = false;
        rttEwmaMs_          = 0;
        minRttMs_           = 0;
        minRttObservedAtMs_ = 0;
        lastAckAtMs_        = 0;
        ackWindowStartMs_   = -1;
        ackWindowItems_     = 0;
        deliveryRate_       = 0.0;
        timeoutCount_       = 0;
        backoffUntilMs_     = 0;
        inFlightId_         = 0;
        clearQueue();
        maxSojournMs_          = 0;
        coalescedCount_        = 0;
        overloadCount_         = 0;
        throttleWindowStartMs_ = -1;
        throttleRequests_      = 0;
        throttleAccepts_       = 0;
    }

    void LotusInjectionScheduler::noteSend(std::int64_t nowMs, std::size_t items) {
        if (items == 0) {
            return;
        }
        pendingSends_.push_back({.sentMs = nowMs, .items = items});
        pendingItems_ += items;
    }

    void LotusInjectionScheduler::noteAck(std::int64_t nowMs, std::size_t items) {
        if (items == 0 || pendingItems_ == 0) {
            return;
        }
        std::size_t  acked      = std::min(items, pendingItems_);
        std::int64_t rttSum     = 0;
        std::size_t  rttSamples = 0;
        while (acked > 0 && !pendingSends_.empty()) {
            auto&              front = pendingSends_.front();
            const std::size_t  take  = std::min(acked, front.items);
            const std::int64_t rtt   = std::max<std::int64_t>(0, nowMs - front.sentMs);
            rttSum += rtt;
            ++rttSamples;
            front.items -= take;
            acked -= take;
            pendingItems_ -= take;
            if (front.items == 0) {
                pendingSends_.pop_front();
            }
        }
        if (rttSamples == 0) {
            return;
        }

        const std::int64_t rttSample = rttSum / static_cast<std::int64_t>(rttSamples);
        if (!hasEvidence_) {
            hasEvidence_        = true;
            rttEwmaMs_          = rttSample;
            minRttMs_           = rttSample;
            minRttObservedAtMs_ = nowMs;
        } else {
            rttEwmaMs_ = ((rttEwmaMs_ * 7) + rttSample) / 8;
            if (rttSample < minRttMs_ || nowMs - minRttObservedAtMs_ > kRttSampleWindowMs) {
                minRttMs_           = rttSample;
                minRttObservedAtMs_ = nowMs;
            }
        }
        lastAckAtMs_    = nowMs;
        timeoutCount_   = 0;
        backoffUntilMs_ = 0;

        if (ackWindowStartMs_ < 0 || nowMs - ackWindowStartMs_ > 1000) {
            ackWindowStartMs_ = nowMs;
            ackWindowItems_   = 0;
        }
        ackWindowItems_ += items;
        const std::int64_t elapsed = std::max<std::int64_t>(nowMs - ackWindowStartMs_, 1);
        if (elapsed >= kRateWindowMs || ackWindowItems_ >= kRateWindowItems) {
            const double rate = static_cast<double>(ackWindowItems_) * 1000.0 / static_cast<double>(elapsed);
            deliveryRate_     = deliveryRate_ <= 0.0 ? rate : ((deliveryRate_ * 0.75) + (rate * 0.25));
            ackWindowStartMs_ = nowMs;
            ackWindowItems_   = 0;
        }
    }

    void LotusInjectionScheduler::noteTimeout(std::int64_t nowMs) {
        ++timeoutCount_;
        const std::uint32_t shift = std::min<std::uint32_t>(timeoutCount_ - 1U, 4U);
        const std::int64_t  bound = std::min<std::int64_t>(kBackoffCapMs, static_cast<std::int64_t>(static_cast<std::uint64_t>(kBackoffBaseMs) << shift));
        const auto          delay = static_cast<std::int64_t>(nextUnit() * static_cast<double>(bound));
        backoffUntilMs_           = nowMs + std::max<std::int64_t>(delay, 0);
    }

    std::uint32_t LotusInjectionScheduler::congestionWindow() const {
        if (!hasEvidence_ || deliveryRate_ <= 0.0) {
            return 1;
        }
        const double bdp = deliveryRate_ * static_cast<double>(minRttMs_) / 1000.0;
        if (bdp < 1.0) {
            return 1;
        }
        return static_cast<std::uint32_t>(std::min<double>(std::floor(bdp), static_cast<double>(kMaxCwnd)));
    }

    std::int64_t LotusInjectionScheduler::pacingIntervalMs() const {
        if (!hasEvidence_ || deliveryRate_ <= 0.0) {
            return 0;
        }
        const double interval = std::ceil(1000.0 / deliveryRate_);
        return static_cast<std::int64_t>(std::clamp<double>(interval, 0.0, static_cast<double>(kMaxPacingDelayMs)));
    }

    std::int64_t LotusInjectionScheduler::pacingDelayMs(std::int64_t /*nowMs*/) const {
        if (!hasEvidence_ || pendingItems_ == 0 || pendingItems_ < congestionWindow()) {
            return 0;
        }
        return pacingIntervalMs();
    }

    std::int64_t LotusInjectionScheduler::ackSlackMs() const {
        if (!hasEvidence_) {
            return kMinAckSlackMs;
        }
        const std::int64_t scaled = (rttEwmaMs_ * 3) + 100;
        return std::clamp(scaled, kMinAckSlackMs, kMaxAckSlackMs);
    }

    std::int64_t LotusInjectionScheduler::deadlineFromNowMs(std::int64_t nowMs, std::size_t remainingItems, std::int64_t configuredIntervalMs) const {
        const std::int64_t interval  = std::max<std::int64_t>(configuredIntervalMs, pacingIntervalMs());
        const std::int64_t remaining = std::max<std::int64_t>(interval * static_cast<std::int64_t>(remainingItems), 0);
        return nowMs + remaining + ackSlackMs();
    }

    std::int64_t LotusInjectionScheduler::backoffRemainingMs(std::int64_t nowMs) const {
        return std::max<std::int64_t>(0, backoffUntilMs_ - nowMs);
    }

    bool LotusInjectionScheduler::beginTransaction(std::uint64_t id, std::int64_t /*nowMs*/) {
        if (inFlightId_ != 0) {
            return false;
        }
        inFlightId_ = id != 0 ? id : 1;
        return true;
    }

    void LotusInjectionScheduler::endTransaction() {
        inFlightId_ = 0;
    }

    void LotusInjectionScheduler::enqueue(InjectionQueueItem item, std::int64_t nowMs) {
        if (item.id == 0) {
            item.id = nextQueueId_++;
        }
        if (item.enqueuedMs == 0) {
            item.enqueuedMs = nowMs;
        }
        if (item.readyAtMs == 0) {
            item.readyAtMs = nowMs;
        }
        if (item.coalesceKey != 0) {
            const auto oldSize = queue_.size();
            std::erase_if(queue_, [&item](const InjectionQueueItem& queued) { return queued.coalesceKey == item.coalesceKey; });
            coalescedCount_ += oldSize - queue_.size();
        }
        if (queue_.size() >= kMaxQueuedItems) {
            // Prefer dropping the lowest-priority (highest enum) or oldest replacement work.
            auto victim = queue_.end();
            for (auto it = queue_.begin(); it != queue_.end(); ++it) {
                if (it->priority == InjectionPriority::LiveKey || it->priority == InjectionPriority::Echo) {
                    continue;
                }
                if (victim == queue_.end() || it->priority > victim->priority || (it->priority == victim->priority && it->enqueuedMs < victim->enqueuedMs)) {
                    victim = it;
                }
            }
            if (victim == queue_.end() || item.priority < victim->priority) {
                if (victim != queue_.end()) {
                    queue_.erase(victim);
                } else if (item.priority > InjectionPriority::Echo) {
                    return;
                }
            } else {
                return;
            }
        }
        queue_.push_back(std::move(item));
    }

    bool LotusInjectionScheduler::hasReady(std::int64_t nowMs) const {
        return std::ranges::any_of(queue_, [nowMs](const InjectionQueueItem& item) { return item.readyAtMs <= nowMs; });
    }

    std::optional<InjectionQueueItem> LotusInjectionScheduler::takeReady(std::int64_t nowMs) {
        auto best = queue_.end();
        for (auto it = queue_.begin(); it != queue_.end(); ++it) {
            if (it->readyAtMs > nowMs) {
                continue;
            }
            if (best == queue_.end() || it->priority < best->priority ||
                (it->priority == best->priority && it->deadlineMs != 0 && (best->deadlineMs == 0 || it->deadlineMs < best->deadlineMs)) ||
                (it->priority == best->priority && it->deadlineMs == best->deadlineMs && it->id < best->id)) {
                best = it;
            }
        }
        if (best == queue_.end()) {
            return std::nullopt;
        }
        const std::int64_t sojourn = std::max<std::int64_t>(0, nowMs - best->enqueuedMs);
        maxSojournMs_              = std::max(maxSojournMs_, sojourn);
        if (sojourn > kCodelIntervalMs) {
            ++overloadCount_;
        }
        InjectionQueueItem item = std::move(*best);
        queue_.erase(best);
        return item;
    }

    void LotusInjectionScheduler::clearQueue() {
        queue_.clear();
    }

    bool LotusInjectionScheduler::admitBackground(std::int64_t nowMs, bool success) {
        if (throttleWindowStartMs_ < 0 || nowMs - throttleWindowStartMs_ >= kThrottleWindowMs) {
            throttleWindowStartMs_ = nowMs;
            throttleRequests_      = 0;
            throttleAccepts_       = 0;
        }
        ++throttleRequests_;
        if (success) {
            ++throttleAccepts_;
        }
        const auto   requests          = static_cast<double>(throttleRequests_);
        const auto   accepts           = static_cast<double>(throttleAccepts_);
        const double rejectProbability = std::max(0.0, (requests - (kThrottleK * accepts)) / (requests + 1.0));
        return nextUnit() >= rejectProbability;
    }

    std::uint64_t LotusInjectionScheduler::nextRandom() {
        std::uint64_t x = randomState_;
        x ^= x >> 12U;
        x ^= x << 25U;
        x ^= x >> 27U;
        randomState_ = x;
        return x * 0x2545F4914F6CDD1DULL;
    }

    double LotusInjectionScheduler::nextUnit() {
        return static_cast<double>(nextRandom() >> 11U) * (1.0 / 9007199254740992.0);
    }

} // namespace fcitx
