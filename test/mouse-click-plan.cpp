// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file mouse-click-plan.cpp
 * @brief Tests for the mouse-click handling rule used by the Preedit mode.
 */

#include "lotus-mode.h"
#include "lotus-utils.h"
#include "test-utils.h"

#include <source_location>

namespace {
    void check(const char* name, bool condition, const std::source_location& location = std::source_location::current()) {
        ::check(name, condition, "mouse clicks must be routed per mode: only Preedit defers to the client", location);
    }
} // namespace

int main() {
    check("preedit defers the click to the client", mouseClickAction(fcitx::LotusMode::Preedit) == MouseClickAction::DeferToClient);
    check("smooth clears the buffers", mouseClickAction(fcitx::LotusMode::Smooth) == MouseClickAction::ClearBuffers);
    check("super smooth clears the buffers", mouseClickAction(fcitx::LotusMode::SuperSmooth) == MouseClickAction::ClearBuffers);
    check("off clears the buffers", mouseClickAction(fcitx::LotusMode::Off) == MouseClickAction::ClearBuffers);
    check("surrounding text clears the buffers", mouseClickAction(fcitx::LotusMode::SurroundingText) == MouseClickAction::ClearBuffers);
    check("emoji clears the buffers", mouseClickAction(fcitx::LotusMode::Emoji) == MouseClickAction::ClearBuffers);

    return checkExitCode("lotus mouse click plan: all checks passed");
}
