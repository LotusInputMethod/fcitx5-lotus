// SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file lotus-golden-smoke.cpp
 * @brief The golden corpus files exist, parse, and keep the column layout the differential tests rely on.
 */
#include "golden-reader.h"
#include "test-utils.h"

#include <algorithm>
#include <source_location>
#include <string>

namespace {
    void check(const char* name, bool condition, const std::source_location& location = std::source_location::current()) {
        ::check(name, condition, "the golden corpus must stay parseable and keep its column layout", location);
    }

    std::string goldenPath(const char* name) {
        return std::string(goldenDir()) + "/" + name;
    }

} // namespace

int run_golden_smoke() {
    const auto charset = readGolden(goldenPath("charset.tsv"));
    const auto core    = readGolden(goldenPath("engine_core.tsv"));
    const auto wrapper = readGolden(goldenPath("key_processor.tsv"));

    check("charset rows", !charset.empty());
    check("engine core rows", !core.empty());
    check("key processor rows", !wrapper.empty());

    check("charset columns", std::ranges::all_of(charset, [](const GoldenRow& row) { return row.fields.size() == 3U; }));
    check("engine core columns", std::ranges::all_of(core, [](const GoldenRow& row) { return row.fields.size() == 9U; }));
    check("key processor columns", std::ranges::all_of(wrapper, [](const GoldenRow& row) { return row.fields.size() == 11U; }));

    // The corpus drives 2000 random sequences plus 48 curated ones.
    check("engine core case count", core.size() > 13000U);
    check("key processor case count", wrapper.size() > 13000U);

    // Hex decoding must round trip: TCVN3 'đ' is the two bytes C2 AE.
    bool foundTcvn3 = false;
    for (const auto& row : charset) {
        if (row.fields[0] == "TCVN3 (ABC)" && row.fields[1] == "U+0111") {
            foundTcvn3 = true;
            check("TCVN3 'đ' bytes", fromHex(row.fields[2]) == "\xC2\xAE");
        }
    }
    check("charset has TCVN3 'đ'", foundTcvn3);
    check("hex decode", fromHex("002041") == std::string("\x00\x20\x41", 3U));
    check("hex decode empty", fromHex("").empty());
    check("hex parse", hexValue("ff08") == 0xFF08U);

    return checkExitCode("lotus golden smoke: charset=" + std::to_string(charset.size()) + " core=" + std::to_string(core.size()) +
                         " key_processor=" + std::to_string(wrapper.size()) + " rows");
}
