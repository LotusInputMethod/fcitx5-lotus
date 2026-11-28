// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file committed-history.cpp
 * @brief Unit test: CommittedHistory tracks committed words/breaks in a bounded
 *        sliding window, handles double-space/hyphen replacements, and reclaims
 *        the previous word when trailing separators are deleted.
 */

#include "lotus-committed-history.h"
#include "test-utils.h"

#include <source_location>
#include <string>
#include <string_view>

namespace {
    void expect(bool ok, const std::string& step, const std::string& expected, const std::string& actual, std::string_view meaning,
                const std::source_location& location = std::source_location::current()) {
        if (ok)
            return;
        reportFailure(step, expected, actual, meaning, location);
    }
} // namespace

int main() {
    // Basic pushText + reclaim after deleting trailing space.
    {
        CommittedHistory history;
        expect(history.empty(), "fresh", "empty", "not empty", "a fresh CommittedHistory must start empty");
        history.pushText(U"tiếng ");
        expect(history.wordCount() == 1 && history.tokenCount() == 2, "push word+space", "1 word, 2 tokens",
               std::to_string(history.wordCount()) + " words, " + std::to_string(history.tokenCount()) + " tokens",
               "pushText must split a committed word and its trailing space into separate tokens");

        const auto reclaimed = history.popLastGraphemeAndTryReclaimWord();
        expect(reclaimed.has_value() && *reclaimed == U"tiếng", "reclaim word", "tiếng", reclaimed.has_value() ? "other" : "none",
               "deleting the trailing space must reclaim the preceding word");
        expect(history.empty(), "empty after reclaim", "empty", "not empty", "reclaiming the only word must leave history empty");
        expect(history.codePointCount() == 0 && history.wordCount() == 0, "counts after reclaim", "0, 0",
               std::to_string(history.codePointCount()) + ", " + std::to_string(history.wordCount()), "reclaiming a word must decrement codePointCount and wordCount to zero");
    }

    // Multiple break characters before a word: ", " requires two BackSpaces.
    {
        CommittedHistory history;
        history.pushText(U"a, ");
        const auto step1 = history.popLastGraphemeAndTryReclaimWord();
        expect(!step1.has_value(), "delete space after comma", "nullopt", "reclaimed", "comma still separates cursor from word 'a'");
        const auto step2 = history.popLastGraphemeAndTryReclaimWord();
        expect(step2.has_value() && *step2 == U"a", "delete comma", "a", step2.has_value() ? "other" : "none", "deleting the last break char must reclaim 'a'");
    }

    // Double-space (". ") and double-hyphen ("—") replacements via replaceTail.
    {
        CommittedHistory history;
        history.pushText(U"chào ");
        history.replaceTail(1, U". ", true);
        expect(history.codePointCount() == 6, "double-space length", "6", std::to_string(history.codePointCount()), "replacing ' ' with '. ' must keep exact codePointCount");
        expect(!history.popLastGraphemeAndTryReclaimWord().has_value(), "ds step1", "nullopt", "reclaimed", "period still remains");
        const auto reclaimed = history.popLastGraphemeAndTryReclaimWord();
        expect(reclaimed.has_value() && *reclaimed == U"chào", "ds step2", "chào", reclaimed.has_value() ? "other" : "none", "deleting '. ' in two backspaces must reclaim 'chào'");

        history.pushText(U"từ-");
        history.replaceTail(1, U"—", true);
        const auto afterEmDash = history.popLastGraphemeAndTryReclaimWord();
        expect(afterEmDash.has_value() && *afterEmDash == U"từ", "em-dash reclaim", "từ", afterEmDash.has_value() ? "other" : "none",
               "deleting single em-dash must immediately reclaim 'từ'");
    }

    // Combining mark grapheme cluster counts as one BackSpace.
    {
        CommittedHistory history;
        history.pushWord(U"a");
        history.pushBreak(std::u32string{U'e', 0x0301});
        const auto reclaimed = history.popLastGraphemeAndTryReclaimWord();
        expect(reclaimed.has_value() && *reclaimed == U"a", "nfd grapheme", "a", reclaimed.has_value() ? "other" : "none",
               "one BackSpace must delete base + combining mark as one grapheme cluster");
    }

    // Sliding window cap: pushing 7 words retains only the newest 5 words.
    {
        CommittedHistory history;
        for (int i = 1; i <= 7; ++i) {
            history.pushWord(std::u32string(1, static_cast<char32_t>(U'0' + i)));
            history.pushBreak(U" ");
        }
        expect(history.wordCount() == 5, "cap wordCount", "5", std::to_string(history.wordCount()), "sliding window must retain at most 5 recent words");
        int expected = 7;
        while (!history.empty()) {
            const auto word = history.popLastGraphemeAndTryReclaimWord();
            if (word.has_value()) {
                expect(word->size() == 1 && (*word)[0] == static_cast<char32_t>(U'0' + expected), "window order", std::to_string(expected),
                       std::to_string(static_cast<int>((*word)[0] - U'0')), "reclaimed words must come back newest-first");
                --expected;
            }
        }
        expect(expected == 2, "dropped oldest 2", "stopped after 3 (expected==2)", std::to_string(expected), "words 1 and 2 must have been evicted from the sliding window");
    }

    // clearAndWipe empties everything.
    {
        CommittedHistory history;
        history.pushText(U"secret ");
        history.clearAndWipe();
        expect(history.empty() && history.wordCount() == 0 && history.codePointCount() == 0, "clearAndWipe", "all 0", "non-zero",
               "clearAndWipe must reset all counts and empty the deque");
    }

    // Control characters (\n, \t) wipe history instead of risking line/indent desync.
    {
        CommittedHistory history;
        history.pushText(U"chào ");
        history.pushText(U"bạn\n");
        expect(history.empty(), "control char wipes", "empty", "not empty", "newlines or tabs must invalidate history");
    }

    // Non-ASCII punctuation (e.g. smart quotes / em-dash) acts as word break.
    {
        CommittedHistory history;
        history.pushText(U"“chào”");
        const auto reclaimed = history.popLastGraphemeAndTryReclaimWord();
        expect(reclaimed.has_value() && *reclaimed == U"chào", "smart quote break", "chào", reclaimed.has_value() ? "other" : "none",
               "closing smart quote must be treated as a word break exposing the word");
    }

    // Move assignment replaces previous destination contents with moved-in tokens.
    {
        CommittedHistory src;
        src.pushText(U"tiếng ");
        CommittedHistory dst;
        dst.pushText(U"cũ ");
        dst = std::move(src);
        expect(dst.wordCount() == 1 && dst.codePointCount() == 6, "move target counts", "1, 6", std::to_string(dst.wordCount()) + ", " + std::to_string(dst.codePointCount()),
               "move assignment must replace old destination counts with moved-in counts");
        const auto reclaimed = dst.popLastGraphemeAndTryReclaimWord();
        expect(reclaimed.has_value() && *reclaimed == U"tiếng", "move target data", "tiếng", reclaimed.has_value() ? "other" : "none",
               "move assignment must preserve moved-in tokens");
        expect(dst.empty(), "move target empty after reclaim", "empty", "not empty", "no stale destination tokens may remain after move assignment");
    }

    return checkExitCode("committed-history: all checks passed");
}
