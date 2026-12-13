/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file common-i18n.h
 * @brief tinygettext-backed translation shared by the addon and the settings app.
 */

#ifndef _COMMON_I18N_H_
#define _COMMON_I18N_H_

#include <string>
#include <string_view>

namespace lotus::i18n {

    /**
     * @brief Selects the interface language and preloads its dictionary.
     * @param vietnamese True for Vietnamese, false for English.
     */
    void setLanguage(bool vietnamese);

    /**
     * @brief Reads InterfaceLanguage from conf/lotus.conf and selects it.
     *
     * Addon only: called from the addon factory before any configuration object is built.
     */
    void configureFromAddonConfig();

    /**
     * @brief Translates an English msgid through the preloaded po dictionary.
     * @param msgid English source string.
     * @return Translated string, or the msgid when no dictionary is loaded or no entry exists.
     */
    [[nodiscard]] std::string translate(std::string_view msgid);

    /**
     * @brief Translates a msgid and keeps the result valid until the next call on this thread.
     * @param msgid English source string.
     * @return Pointer to a thread-local translation buffer.
     */
    [[nodiscard]] const char* translateCStr(const char* msgid);

} // namespace lotus::i18n

#endif // _COMMON_I18N_H_
