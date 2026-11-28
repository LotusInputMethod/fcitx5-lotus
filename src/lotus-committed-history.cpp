/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

#include "lotus-committed-history.h"
#include "utils.h"

#include <algorithm>
#include <cstring>
#include <span>
#include <utility>

namespace {
    bool isControlChar(char32_t codePoint) {
        return codePoint < 0x20U || codePoint == 0x7FU;
    }

    bool isHistoryBreakChar(char32_t codePoint) {
        if (lotus::utils::isWordBreakSymbol(codePoint)) {
            return true;
        }
        switch (codePoint) {
            case U'\u00A0': // NBSP
            case U'–':      // en-dash
            case U'—':      // em-dash
            case U'‘':
            case U'’':
            case U'“':
            case U'”':
            case U'…': return true;
            default: return false;
        }
    }
} // namespace

CommittedHistory::~CommittedHistory() {
    clearAndWipe();
}

CommittedHistory::CommittedHistory(CommittedHistory&& other) noexcept :
    tokens_(std::move(other.tokens_)), wordCount_(std::exchange(other.wordCount_, 0)), codePointCount_(std::exchange(other.codePointCount_, 0)) {}

CommittedHistory& CommittedHistory::operator=(CommittedHistory&& other) noexcept {
    if (this != &other) {
        clearAndWipe();
        tokens_         = std::move(other.tokens_);
        wordCount_      = std::exchange(other.wordCount_, 0);
        codePointCount_ = std::exchange(other.codePointCount_, 0);
    }
    return *this;
}

bool CommittedHistory::empty() const {
    return tokens_.empty();
}

size_t CommittedHistory::tokenCount() const {
    return tokens_.size();
}

size_t CommittedHistory::wordCount() const {
    return wordCount_;
}

size_t CommittedHistory::codePointCount() const {
    return codePointCount_;
}

void CommittedHistory::wipeString(std::u32string& text) {
    if (!text.empty()) {
        explicit_bzero(text.data(), text.size() * sizeof(char32_t));
    }
    text.clear();
}

void CommittedHistory::popFrontToken() {
    if (tokens_.empty()) {
        return;
    }
    CommittedToken& front = tokens_.front();
    codePointCount_ -= front.text.size();
    if (!front.isWordBreak && wordCount_ > 0) {
        --wordCount_;
    }
    wipeString(front.text);
    tokens_.pop_front();
}

void CommittedHistory::popBackToken() {
    if (tokens_.empty()) {
        return;
    }
    CommittedToken& back = tokens_.back();
    codePointCount_ -= back.text.size();
    if (!back.isWordBreak && wordCount_ > 0) {
        --wordCount_;
    }
    wipeString(back.text);
    tokens_.pop_back();
}

void CommittedHistory::trimToCap() {
    while (!tokens_.empty() && (wordCount_ > kMaxWords || tokens_.size() > kMaxTokens || codePointCount_ > kMaxCodePoints)) {
        popFrontToken();
        while (!tokens_.empty() && tokens_.front().isWordBreak) {
            popFrontToken();
        }
    }
}

void CommittedHistory::appendToken(std::u32string_view text, bool isWordBreak) {
    if (text.empty()) {
        return;
    }
    if (text.size() > kMaxCodePoints || std::ranges::any_of(text, isControlChar)) {
        clearAndWipe();
        return;
    }

    if (isWordBreak && !tokens_.empty() && tokens_.back().isWordBreak) {
        tokens_.back().text.append(text);
        codePointCount_ += text.size();
    } else {
        tokens_.push_back(CommittedToken{
            .text        = std::u32string(text),
            .isWordBreak = isWordBreak,
        });
        codePointCount_ += text.size();
        if (!isWordBreak) {
            ++wordCount_;
        }
    }
    trimToCap();
}

void CommittedHistory::pushWord(std::u32string_view word) {
    appendToken(word, false);
}

void CommittedHistory::pushBreak(std::u32string_view separator) {
    appendToken(separator, true);
}

void CommittedHistory::pushText(std::u32string_view text) {
    if (text.empty()) {
        return;
    }
    if (std::ranges::any_of(text, isControlChar)) {
        clearAndWipe();
        return;
    }

    size_t start = 0;
    while (start < text.size()) {
        const bool isBreak = isHistoryBreakChar(text[start]);
        size_t     end     = start + 1;
        while (end < text.size() && isHistoryBreakChar(text[end]) == isBreak) {
            ++end;
        }
        appendToken(text.substr(start, end - start), isBreak);
        start = end;
    }
}

void CommittedHistory::replaceTail(size_t popCodePoints, std::u32string_view replacement, bool isBreak) {
    size_t remaining = popCodePoints;
    while (remaining > 0 && !tokens_.empty()) {
        CommittedToken& back = tokens_.back();
        if (back.text.size() <= remaining) {
            remaining -= back.text.size();
            popBackToken();
        } else {
            const size_t newLen = back.text.size() - remaining;
            const auto   tail   = std::span(back.text).subspan(newLen);
            explicit_bzero(tail.data(), tail.size_bytes());
            back.text.resize(newLen);
            codePointCount_ -= remaining;
            remaining = 0;
        }
    }
    appendToken(replacement, isBreak);
}

std::optional<std::u32string> CommittedHistory::popLastGraphemeAndTryReclaimWord() {
    if (tokens_.empty()) {
        return std::nullopt;
    }

    CommittedToken& back = tokens_.back();
    if (!back.text.empty()) {
        size_t removeCount = 1;
        while (removeCount < back.text.size() && isCombiningMark(back.text[back.text.size() - removeCount])) {
            ++removeCount;
        }
        const size_t newLen = back.text.size() - removeCount;
        const auto   tail   = std::span(back.text).subspan(newLen);
        explicit_bzero(tail.data(), tail.size_bytes());
        back.text.resize(newLen);
        codePointCount_ -= removeCount;
    }

    if (back.text.empty()) {
        popBackToken();
    }

    if (!tokens_.empty() && !tokens_.back().isWordBreak) {
        std::u32string reclaimed = tokens_.back().text;
        popBackToken();
        return reclaimed;
    }

    return std::nullopt;
}

void CommittedHistory::clearAndWipe() {
    for (CommittedToken& token : tokens_) {
        wipeString(token.text);
    }
    tokens_.clear();
    wordCount_      = 0;
    codePointCount_ = 0;
}
