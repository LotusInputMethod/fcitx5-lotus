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
     * @brief Selects the interface language; English makes translate() return the msgid.
     * @param vietnamese True for Vietnamese, false for English.
     */
    void setLanguage(bool vietnamese);

    /**
     * @brief Reads the selected interface language.
     * @return True when the active language is Vietnamese.
     */
    [[nodiscard]] bool isVietnamese();

    /**
     * @brief Reports whether setLanguage() was called or the addon bootstrap already ran.
     * @return True when the language is already configured.
     */
    [[nodiscard]] bool isLanguageConfigured();

    /**
     * @brief Translates an English msgid through the po dictionaries.
     * @param msgid English source string.
     * @return Translated string, or the msgid when there is no translation.
     */
    [[nodiscard]] std::string translate(std::string_view msgid);

    /**
     * @brief Translates a msgid and keeps the result valid until the next call on this thread.
     * @param msgid English source string.
     * @return Pointer to a thread-local translation buffer.
     */
    [[nodiscard]] const char* translateCStr(const char* msgid);

    /**
     * @brief Addon bootstrap: reads InterfaceLanguage from conf/lotus.conf once, then translates.
     * @param msgid English source string.
     * @return Pointer to a thread-local translation buffer.
     */
    [[nodiscard]] const char* translateForAddon(const char* msgid);

} // namespace lotus::i18n

#endif // _COMMON_I18N_H_
