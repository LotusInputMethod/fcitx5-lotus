// tinygettext - A gettext replacement that works directly on .po files
// Copyright (c) 2006 Ingo Ruhnke <grumbel@gmail.com>
//
// This software is provided 'as-is', without any express or implied
// warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose,
// including commercial applications, and to alter it and redistribute it
// freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not
//    claim that you wrote the original software. If you use this software
//    in a product, an acknowledgement in the product documentation would be
//    appreciated but is not required.
// 2. Altered source versions must be plainly marked as such, and must not be
//    misrepresented as being the original software.
// 3. This notice may not be removed or altered from any source distribution.
//
// Modified for fcitx5-lotus: adapted to the project's i18n needs (not the original upstream file).

#include <cassert>

#include <utility>

#include "tinygettext/log_stream.hpp"
#include "tinygettext/dictionary.hpp"

namespace tinygettext {

    namespace {

        std::ostream& operator<<(std::ostream& o, const std::vector<std::string>& v) {
            for (auto it = v.begin(); it != v.end(); ++it) {
                if (it != v.begin())
                    o << ", ";
                o << "'" << *it << "'";
            }
            return o;
        }

    } // namespace

    Dictionary::Dictionary(std::string charset_) : charset(std::move(charset_)) {}

    Dictionary::~Dictionary() = default;

    std::string Dictionary::get_charset() const {
        return charset;
    }

    void Dictionary::set_plural_forms(const PluralForms& plural_forms_) {
        plural_forms = plural_forms_;
    }

    PluralForms Dictionary::get_plural_forms() const {
        return plural_forms;
    }

    std::string Dictionary::translate_plural(const std::string& msgid, const std::string& msgidplural, int num) const {
        return translate_plural(entries, msgid, msgidplural, num);
    }

    std::string Dictionary::translate_plural(const Entries& dict, const std::string& msgid, const std::string& msgidplural, int num) const {
        auto it = dict.find(msgid);
        if (it == dict.end()) {
            log_info << "Couldn't translate: " << msgid << '\n';
            log_info << "Candidates: " << '\n';
            for (it = dict.begin(); it != dict.end(); ++it) {
                log_info << "'" << it->first << "'" << '\n';
            }
            if (num == 1) { // default to english rules
                return msgid;
            }
            return msgidplural;
        }

        unsigned int                    n       = plural_forms.get_plural(num);
        const std::vector<std::string>& msgstrs = it->second;
        if (n >= msgstrs.size()) {
            log_error << "Plural translation not available (and not set to empty): '" << msgid << "'" << '\n';
            log_error << "Missing plural form: " << n << '\n';
            return msgid;
        }

        if (!msgstrs[n].empty()) {
            return msgstrs[n];
        }
        if (num == 1) { // default to english rules
            return msgid;
        }
        return msgidplural;
    }

    std::string Dictionary::translate(const std::string& msgid) const {
        return translate(entries, msgid);
    }

    std::string Dictionary::translate(const Entries& dict, const std::string& msgid) const {
        auto i = dict.find(msgid);
        if (i != dict.end() && !i->second.empty()) {
            return i->second[0];
        }
        log_info << "Couldn't translate: " << msgid << '\n';

        if (m_has_fallback) {
            return m_fallback->translate(msgid);
        }
        return msgid;
    }

    std::string Dictionary::translate_ctxt(const std::string& msgctxt, const std::string& msgid) const {
        auto i = ctxt_entries.find(msgctxt);
        if (i != ctxt_entries.end()) {
            return translate(i->second, msgid);
        }
        log_info << "Couldn't translate: " << msgid << '\n';
        return msgid;
    }

    std::string Dictionary::translate_ctxt_plural(const std::string& msgctxt, const std::string& msgid, const std::string& msgidplural, int num) const {
        auto i = ctxt_entries.find(msgctxt);
        if (i != ctxt_entries.end()) {
            return translate_plural(i->second, msgid, msgidplural, num);
        }
        log_info << "Couldn't translate: " << msgid << '\n';
        if (num != 1) { // default to english
            return msgidplural;
        }
        return msgid;
    }

    void Dictionary::add_translation(const std::string& msgid, const std::string& msgid_plural, const std::vector<std::string>& msgstrs) {
        std::vector<std::string>& vec = entries[msgid];
        if (vec.empty()) {
            vec = msgstrs;
        } else if (vec != msgstrs) {
            log_warning << "collision in add_translation: '" << msgid << "', '" << msgid_plural << "' -> [" << vec << "] vs [" << msgstrs << "]" << '\n';
            vec = msgstrs;
        }
    }

    void Dictionary::add_translation(const std::string& msgid, const std::string& msgstr) {
        std::vector<std::string>& vec = entries[msgid];
        if (vec.empty()) {
            vec.push_back(msgstr);
        } else if (vec[0] != msgstr) {
            log_warning << "collision in add_translation: '" << msgid << "' -> '" << msgstr << "' vs '" << vec[0] << "'" << '\n';
            vec[0] = msgstr;
        }
    }

    void Dictionary::add_translation(const std::string& msgctxt, const std::string& msgid, const std::string& msgid_plural, const std::vector<std::string>& msgstrs) {
        std::vector<std::string>& vec = ctxt_entries[msgctxt][msgid];
        if (vec.empty()) {
            vec = msgstrs;
        } else if (vec != msgstrs) {
            log_warning << "collision in add_translation: '" << msgctxt << "', '" << msgid << "', '" << msgid_plural << "' -> [" << vec << "] vs [" << msgstrs << "]" << '\n';
            vec = msgstrs;
        }
    }

    void Dictionary::add_translation(const std::string& msgctxt, const std::string& msgid, const std::string& msgstr) {
        std::vector<std::string>& vec = ctxt_entries[msgctxt][msgid];
        if (vec.empty()) {
            vec.push_back(msgstr);
        } else if (vec[0] != msgstr) {
            log_warning << "collision in add_translation: '" << msgctxt << "', '" << msgid << "' -> '" << vec[0] << "' vs '" << msgstr << "'" << '\n';
            vec[0] = msgstr;
        }
    }

} // namespace tinygettext

/* EOF */
