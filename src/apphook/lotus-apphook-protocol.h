/*
 * SPDX-FileCopyrightText: 2026 Kazoku <k4zoku@disr.it>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file lotus-apphook-protocol.h
 * @brief Defines messages and the shared abstract Unix socket address.
 */

#ifndef _SRC_LOTUS_APPHOOK_PROTOCOL_H_
#define _SRC_LOTUS_APPHOOK_PROTOCOL_H_

#include "common-export.h"
#include "lotus-apphook-keys.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <sys/socket.h>
#include <sys/un.h>

namespace lotus::apphook {

    constexpr uint32_t kMagic                  = 0x4c485031; // LHP1
    constexpr uint16_t kVersion                = 1;
    constexpr size_t   kMaxOps                 = 128;
    constexpr size_t   kMaxTaps                = 4096;
    constexpr size_t   kMaxTasks               = 64;
    constexpr size_t   kMaxPeers               = 128;
    constexpr uint32_t kReadyFocused           = 1U; ///< Focus snapshot carried by Ready.
    constexpr uint32_t kCompleteMayHaveApplied = 1U; ///< A failed request already delivered synthetic input.

    // The 16-bit enum base types are part of the Request/Response wire layout.
    /** @brief Commands sent from the Fcitx5 addon to an application hook. */
    enum class Command : uint16_t { // NOLINT(performance-enum-size)
        Emit   = 1,
        Cancel = 2,
    };

    /**
     * @brief Responses from the application hook.
     * Complete(0) means all synthetic key presses reached the frontend event
     * API. Xlib releases may remain queued for a filtered reader. It does not
     * acknowledge toolkit dispatch or text mutation. Errors with
     * kCompleteMayHaveApplied indicate partial delivery.
     */
    enum class ResponseKind : uint16_t { // NOLINT(performance-enum-size) wire layout
        Ready    = 1,
        Complete = 2,
        Focus    = 3,
    };

    /** @brief Versioned keyboard request with optional operations. */
    struct Request {
        uint32_t                          magic     = kMagic;
        uint16_t                          version   = kVersion;
        Command                           type      = Command::Emit;
        uint64_t                          requestId = 0;
        uint32_t                          count     = 0;
        uint32_t                          reserved  = 0;
        std::array<KeyOperation, kMaxOps> ops{};
    };

    /** @brief Hook readiness with initial focus, subsequent focus notifications or request completion. */
    struct Response {
        uint32_t     magic     = kMagic;
        uint16_t     version   = kVersion;
        ResponseKind type      = ResponseKind::Ready;
        int32_t      status    = 0;
        uint32_t     reserved  = 0; ///< Ready: focus flag; Focus: monotonic ms stamp, 0 if unknown; Complete: partial-delivery flag.
        uint64_t     requestId = 0;
    };

    constexpr size_t kRequestHeaderSize = offsetof(Request, ops);
    static_assert(kRequestHeaderSize == 24);
    static_assert(sizeof(Response) == 24);
    static_assert(sizeof(KeyOperation) == 12);

    /**
     * @brief Builds one UID-scoped abstract socket address in the current network namespace.
     * @param address Output Unix address, including an initial NUL byte.
     * @param size Output sockaddr length without a trailing NUL terminator.
     * @return True when the name fits in sun_path without truncation.
     */
    // LOTUS_EXPORT: also read by the headless tests through lotus_test_core.
    bool LOTUS_EXPORT socketAddress(sockaddr_un& address, socklen_t& size);

} // namespace lotus::apphook

#endif // _SRC_LOTUS_APPHOOK_PROTOCOL_H_
