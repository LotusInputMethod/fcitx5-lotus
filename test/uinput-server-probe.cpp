// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file uinput-server-probe.cpp
 * @brief The uinput probe reflects whether the keyboard server is reachable over kbSocket.
 */
#include "kb-socket-listener.h"
#include "lotus-kb-sender.h"
#include "lotus-utils.h"
#include "test-input-context.h"
#include "test-utils.h"

#include <cstdlib>
#include <source_location>

namespace {
    void check(const char* name, bool condition, const std::source_location& location = std::source_location::current()) {
        ::check(name, condition, "the uinput probe must reflect whether the keyboard server is reachable", location);
    }
} // namespace

int main() {
    configureTestPaths("fcitx5-lotus-uinput-server-probe");
    if (std::getenv("LOTUS_SOCKET_NAMESPACE") == nullptr) {
        reportFailure("socket namespace", "LOTUS_SOCKET_NAMESPACE set", "unset", "without the ctest namespace the probe would observe the session's live socket");
        return 1;
    }
    KbSender sender(buildSocketPath("kbSocket"));

    check("no server is detected before the socket exists", !sender.ensureConnected());

    KbSocketListener listener;
    if (!listener.valid())
        return 1;
    check("a listening keyboard socket is detected as a running server", sender.ensureConnected());

    sender.close();
    check("a dropped connection is re-established", sender.ensureConnected());

    return checkExitCode("lotus uinput server probe: all checks passed");
}
