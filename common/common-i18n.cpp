/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file common-i18n.cpp
 * @brief tinygettext dictionary management for the addon and the settings app.
 */

#include "common-i18n.h"

#include <fcitx-config/iniparser.h>
#include <fcitx-config/rawconfig.h>

#include <filesystem>
#include <memory>
#include <mutex>
#include <system_error>

#include <tinygettext/dictionary_manager.hpp>
#include <tinygettext/language.hpp>
#include <tinygettext/log.hpp>

namespace {
    std::mutex                      g_mutex;
    bool                            g_vietnamese = true;
    bool                            g_configured = false;

    tinygettext::DictionaryManager& manager() {
        static std::unique_ptr<tinygettext::DictionaryManager> instance = [] {
            auto dictManager = std::make_unique<tinygettext::DictionaryManager>("UTF-8");
            tinygettext::Log::set_log_info_callback(nullptr); // no "Couldn't translate" spam
            std::error_code error;
            if (std::filesystem::is_directory(LOTUS_PO_INSTALL_DIR, error)) {
                dictManager->add_directory(LOTUS_PO_INSTALL_DIR);
            }
            error.clear();
            if (std::filesystem::is_directory(LOTUS_PO_SOURCE_DIR, error)) {
                dictManager->add_directory(LOTUS_PO_SOURCE_DIR);
            }
            dictManager->set_language(tinygettext::Language::from_spec("vi"));
            return dictManager;
        }();
        return *instance;
    }
} // namespace

namespace lotus::i18n {

    void setLanguage(bool vietnamese) {
        const std::scoped_lock lock(g_mutex);
        if (g_configured && g_vietnamese == vietnamese) {
            return;
        }
        g_vietnamese = vietnamese;
        g_configured = true;
        manager().set_language(tinygettext::Language::from_spec(vietnamese ? "vi" : "en"));
    }

    bool isVietnamese() {
        const std::scoped_lock lock(g_mutex);
        return g_vietnamese;
    }

    bool isLanguageConfigured() {
        const std::scoped_lock lock(g_mutex);
        return g_configured;
    }

    std::string translate(std::string_view msgid) {
        if (msgid.empty()) {
            return {};
        }
        const std::scoped_lock lock(g_mutex);
        return manager().get_dictionary().translate(std::string(msgid));
    }

    const char* translateCStr(const char* msgid) {
        thread_local std::string buffer;
        buffer = translate(msgid == nullptr ? std::string_view{} : std::string_view(msgid));
        return buffer.c_str();
    }

    const char* translateForAddon(const char* msgid) {
        static std::once_flag bootstrap;
        std::call_once(bootstrap, [] {
            if (isLanguageConfigured()) {
                return;
            }
            fcitx::RawConfig raw;
            fcitx::readAsIni(raw, "conf/lotus.conf");
            const std::string* value   = raw.valueByPath("InterfaceLanguage");
            const bool         english = value != nullptr && (*value == "English" || *value == "0");
            setLanguage(!english); // missing key = Vietnamese (default option)
        });
        return translateCStr(msgid);
    }

} // namespace lotus::i18n
