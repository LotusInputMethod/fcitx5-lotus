// SPDX-FileCopyrightText: 2026 LotusInputMethod contributors
//
// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file apphook-unit.cpp
 * @brief Unit test for the pure apphook logic both peers share: KeySequence, XFocusState,
 *        hasPollEvents, retryOnEintr and the per-UID abstract socket address.
 */

#include "apphook/lotus-apphook-fd.h"
#include "apphook/lotus-apphook-keys.h"
#include "apphook/lotus-apphook-protocol.h"
#include "apphook/lotus-apphook-sequence.h"
#include "apphook/lotus-apphook-xfocus.h"
#include "test-utils.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <source_location>
#include <string>
#include <vector>

#include <poll.h>
#include <sys/un.h>
#include <unistd.h>

namespace {

    using lotus::apphook::hasPollEvents;
    using lotus::apphook::kModifierAlt;
    using lotus::apphook::kModifierCtrl;
    using lotus::apphook::kModifierShift;
    using lotus::apphook::kModifierSuper;
    using lotus::apphook::KeyEdge;
    using lotus::apphook::KeyOperation;
    using lotus::apphook::KeySequence;
    using lotus::apphook::retryOnEintr;
    using lotus::apphook::socketAddress;

    // XID 0 is XCB_NONE/None, as in the Xlib and XCB instantiations.
    using FocusState                  = lotus::apphook::XFocusState<uint32_t, 0>;
    constexpr uint32_t kInvalidWindow = 0;

    KeyOperation       tap(uint32_t keycode, uint32_t modifiers, uint32_t count) {
        return {.keycode = keycode, .modifiers = modifiers, .count = count};
    }

    std::string edgeStr(const std::optional<KeyEdge>& edge) {
        if (!edge) {
            return "none";
        }
        return std::to_string(edge->keycode) + "/" + std::to_string(edge->modifiers) + (edge->pressed ? " press" : " release");
    }

    void check(const char* name, bool condition, const std::source_location& location = std::source_location::current()) {
        ::check(name, condition, "the apphook logic shared by the hook and the server must hold", location);
    }

    void checkEdge(const char* name, const KeySequence& sequence, const char* wanted, const std::source_location& location = std::source_location::current()) {
        const std::string got = edgeStr(sequence.current());
        if (got != wanted) {
            reportFailure(name, wanted, got, "KeySequence must walk the burst edges in order", location);
        }
    }

} // namespace

int main() {
    // KeySequence walks one burst: press then release per tap, empty operations skipped.
    const std::vector<KeyOperation> burst = {tap(14, 0, 1), tap(0, 0, 0), tap(30, kModifierCtrl, 1)};
    KeySequence                     sequence(burst);
    checkEdge("first edge is the press of the first key", sequence, "14/0 press");
    sequence.advance();
    checkEdge("second edge releases the same key", sequence, "14/0 release");
    sequence.advance();
    checkEdge("empty operation is skipped", sequence, "30/2 press");
    sequence.advance();
    checkEdge("last edge is the release of the last key", sequence, "30/2 release");
    sequence.advance();
    check("burst completes after the last release", sequence.completed());
    check("no current edge after completion", !sequence.current().has_value());
    sequence.advance();
    check("advance past the end is a no-op", sequence.completed());

    const std::vector<KeyOperation> leading = {tap(0, 0, 0), tap(14, 0, 1)};
    KeySequence                     leadingSequence(leading);
    checkEdge("reset skips leading empty operations", leadingSequence, "14/0 press");

    const std::vector<KeyOperation> triple = {tap(14, 0, 3)};
    KeySequence                     multi(triple);
    std::vector<bool>               edges;
    while (!multi.completed() && edges.size() < 16) {
        const std::optional<KeyEdge> edge = multi.current();
        if (!edge) {
            break;
        }
        edges.push_back(edge->pressed);
        multi.advance();
    }
    check("tap count replays one pair per count", edges.size() == 6 && edges == std::vector<bool>{true, false, true, false, true, false});
    const std::vector<KeyOperation> retry = {tap(30, kModifierCtrl, 1)};
    multi.reset(retry);
    checkEdge("reset rewalks the new burst", multi, "30/2 press");

    // XFocusState: keys flow before any focus event, and stop after a FocusOut.
    FocusState focus;
    check("unobserved display forwards keys", focus.acceptsKey());
    check("fresh state tracks no window", focus.target == kInvalidWindow && focus.focus == kInvalidWindow);
    focus.keyTarget(200);
    check("keyTarget records the window before FocusIn", focus.target == 200 && focus.focus == kInvalidWindow);
    focus.enter(100);
    check("enter marks the window focused", focus.focused && focus.focus == 100 && focus.target == 100);
    focus.keyTarget(300);
    check("keyTarget follows the keyboard window", focus.target == 300 && focus.focus == 100);
    focus.leave(900);
    check("leave of another window keeps focus", focus.focused && focus.focus == 100);
    focus.leave(100);
    check("leaving the focused window clears tracking", !focus.focused && focus.focus == kInvalidWindow && focus.target == kInvalidWindow);
    check("display refuses retargeting after FocusOut", !focus.acceptsKey());
    focus.keyTarget(400);
    check("keyTarget is ignored while unfocused", focus.target == kInvalidWindow);
    focus.keyTarget(400, false);
    check("unconditional keyTarget overrides the gate", focus.target == 400);

    // hasPollEvents tests revents without signed-bit arithmetic.
    check("POLLIN is detected", hasPollEvents(POLLIN, POLLIN));
    check("any requested bit matches", hasPollEvents(POLLIN, POLLIN | POLLHUP));
    check("peer errors are detected", hasPollEvents(POLLERR | POLLHUP, POLLERR | POLLHUP | POLLNVAL));
    check("POLLOUT is detected", hasPollEvents(POLLIN | POLLOUT, POLLOUT));
    check("no revents matches nothing", !hasPollEvents(0, POLLIN));
    check("unrelated bits do not match", !hasPollEvents(POLLIN, POLLERR | POLLHUP | POLLNVAL));

    // retryOnEintr retries only signal interruptions.
    int       calls     = 0;
    const int recovered = retryOnEintr([&calls] {
        ++calls;
        if (calls < 3) {
            errno = EINTR;
            return -1;
        }
        errno = 0;
        return 42;
    });
    check("interrupted call is retried", recovered == 42 && calls == 3);
    calls              = 0;
    const int rejected = retryOnEintr([&calls] {
        ++calls;
        errno = EACCES;
        return -1;
    });
    check("permanent failure is not retried", rejected == -1 && calls == 1);
    const int immediate = retryOnEintr([] {
        errno = 0;
        return 7;
    });
    check("successful call runs once", immediate == 7);

    // Both peers build the same per-UID abstract address.
    sockaddr_un address{};
    socklen_t   addressSize = 0;
    check("socket address builds", socketAddress(address, addressSize));
    const std::string name = "lotus-apphook-v1-" + std::to_string(getuid());
    check("socket lives in the abstract namespace", address.sun_path[0] == '\0');
    check("socket name carries the version and the uid", std::memcmp(&address.sun_path[1], name.data(), name.size()) == 0);
    const socklen_t wantSize = offsetof(sockaddr_un, sun_path) + static_cast<socklen_t>(name.size()) + 1;
    check(addressSize == wantSize, "address length covers the name", std::to_string(wantSize), std::to_string(addressSize),
          "bind() gets the length without a trailing NUL for abstract names");
    sockaddr_un again{};
    socklen_t   againSize = 0;
    check("socket address is deterministic", socketAddress(again, againSize) && addressSize == againSize && std::memcmp(&address, &again, sizeof(address)) == 0);

    // Default-initialized wire messages already carry the magic and version the peer validates.
    const lotus::apphook::Request request{};
    check("default request carries the wire magic",
          request.magic == lotus::apphook::kMagic && request.version == lotus::apphook::kVersion && request.type == lotus::apphook::Command::Emit && request.requestId == 0 &&
              request.count == 0 && request.reserved == 0);
    const lotus::apphook::Response response{};
    check("default response carries the wire magic",
          response.magic == lotus::apphook::kMagic && response.version == lotus::apphook::kVersion && response.type == lotus::apphook::ResponseKind::Ready &&
              response.status == 0 && response.requestId == 0);
    check("modifier bits fit the wire mask", kModifierShift == 1U && kModifierCtrl == 2U && kModifierAlt == 4U && kModifierSuper == 8U);

    return checkExitCode("apphook unit: all checks passed");
}
