/*
 * SPDX-FileCopyrightText: 2026 Nguyễn Hoàng Kỳ  <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 */

/**
 * @file common-abstract-socket.h
 * @brief Abstract-namespace AF_UNIX address helper shared by the addon, the application hook and the server.
 */

#ifndef _COMMON_ABSTRACT_SOCKET_H_
#define _COMMON_ABSTRACT_SOCKET_H_

#include <string>
#include <sys/socket.h>
#include <sys/un.h>

/**
 * @brief An abstract-namespace AF_UNIX address together with the length bind() needs.
 */
struct AbstractSocket {
    struct sockaddr_un address{};  ///< Address; sun_path[0] = '\0' marks the abstract namespace
    socklen_t          length = 0; ///< Length to pass to bind()

    /**
     * @brief Views the address as the generic sockaddr bind() expects.
     * @return Borrowed pointer to the embedded address, owned by this object.
     */
    [[nodiscard]] const struct sockaddr* asSockaddr() const {
        return reinterpret_cast<const struct sockaddr*>(&address); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    }
};

/**
 * @brief Builds the abstract socket address of a path, truncating to the kernel limit.
 * @param path Abstract socket name, without the leading NUL.
 * @return Address ready for bind().
 */
AbstractSocket makeAbstractSocket(const std::string& path);

#endif // _COMMON_ABSTRACT_SOCKET_H_
