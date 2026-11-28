/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file lotus-committed-history.h
 * @brief Bounded in-memory shadow buffer of recently committed words and breaks.
 *
 * Keeps at most kMaxWords recent words (within kMaxTokens and kMaxCodePoints)
 * in RAM per InputContext so BackSpace can step back into the previous word
 * without SurroundingText support. Memory is explicitly zeroed on wipe/drop.
 */

#ifndef _FCITX5_LOTUS_COMMITTED_HISTORY_H_
#define _FCITX5_LOTUS_COMMITTED_HISTORY_H_

#include "lotus-utils.h"

#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

/**
 * @brief Single token in the committed shadow history.
 */
struct CommittedToken {
    std::u32string text;
    bool           isWordBreak = false;
};

/**
 * @brief Bounded sliding-window history of committed words and separators.
 */
class LOTUS_EXPORT CommittedHistory {
  public:
    CommittedHistory() = default;
    ~CommittedHistory();
    CommittedHistory(const CommittedHistory&)                = delete;
    CommittedHistory& operator=(const CommittedHistory&)     = delete;
    CommittedHistory(CommittedHistory&&) noexcept            = default;
    CommittedHistory& operator=(CommittedHistory&&) noexcept = default;

    /**
     * @brief Checks whether the history has no tokens.
     * @return True when empty.
     */
    [[nodiscard]] bool empty() const;

    /**
     * @brief Number of tokens currently stored.
     * @return Token count.
     */
    [[nodiscard]] size_t tokenCount() const;

    /**
     * @brief Number of non-break word tokens currently stored.
     * @return Word count.
     */
    [[nodiscard]] size_t wordCount() const;

    /**
     * @brief Total number of UTF-32 code points currently stored.
     * @return Code point count.
     */
    [[nodiscard]] size_t codePointCount() const;

    /**
     * @brief Appends a word token that can later be reclaimed for tone editing.
     * @param word Committed word text.
     */
    void pushWord(std::u32string_view word);

    /**
     * @brief Appends a word-break token (space, punctuation, digit, symbol).
     * @param separator Committed separator text.
     */
    void pushBreak(std::u32string_view separator);

    /**
     * @brief Splits text into word and break tokens and appends them.
     * @param text Committed text.
     */
    void pushText(std::u32string_view text);

    /**
     * @brief Replaces trailing code points (used for double-space / double-hyphen).
     * @param popCodePoints Number of trailing code points to remove.
     * @param replacement Replacement text to append.
     * @param isBreak Whether the replacement is a word break.
     */
    void replaceTail(size_t popCodePoints, std::u32string_view replacement, bool isBreak);

    /**
     * @brief Removes one grapheme cluster from the tail and reclaims a preceding word if exposed.
     * @return Reclaimed word when the trailing separator was fully deleted and a word is at the tail.
     */
    std::optional<std::u32string> popLastGraphemeAndTryReclaimWord();

    /**
     * @brief Zeroes all stored string buffers and clears the history.
     */
    void clearAndWipe();

  private:
    static constexpr size_t    kMaxWords      = 5;
    static constexpr size_t    kMaxTokens     = 12;
    static constexpr size_t    kMaxCodePoints = 64;

    std::deque<CommittedToken> tokens_;
    size_t                     wordCount_      = 0;
    size_t                     codePointCount_ = 0;

    static void                wipeString(std::u32string& text);
    void                       appendToken(std::u32string_view text, bool isWordBreak);
    void                       popFrontToken();
    void                       popBackToken();
    void                       trimToCap();
};

#endif // _FCITX5_LOTUS_COMMITTED_HISTORY_H_
