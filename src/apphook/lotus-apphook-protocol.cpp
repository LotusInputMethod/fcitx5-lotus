/*
 * SPDX-FileCopyrightText: 2026 Kazoku <k4zoku@disr.it>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file lotus-apphook-protocol.cpp
 * @brief Builds the per-UID abstract Unix socket address.
 */

#include "lotus-apphook-protocol.h"

#include "common-abstract-socket.h"

#include <string>
#include <unistd.h>

namespace lotus::apphook {

    bool socketAddress(sockaddr_un& address, socklen_t& size) {
        const std::string name = "lotus-apphook-v1-" + std::to_string(getuid());
        if (name.size() > sizeof(address.sun_path) - 2U) {
            return false;
        }
        const AbstractSocket socket = makeAbstractSocket(name);
        address                     = socket.address;
        size                        = socket.length;
        return true;
    }

} // namespace lotus::apphook
