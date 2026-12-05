/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "i18n_bridge.h"

#include <QLocale>
#include <clocale>
#include <libintl.h>

#ifndef LOCALE_DIR
#define LOCALE_DIR "/usr/share/locale"
#endif

namespace {
    constexpr const char* kTextDomain = "fcitx5-lotus";
} // namespace

QString interfaceLanguageLocale(const QVariantMap& values) {
    const QVariant value = values.value(QStringLiteral("InterfaceLanguage"));
    if (value.toString() == QStringLiteral("Vietnamese") || value.toInt() == 1) {
        return QStringLiteral("vi_VN");
    }
    return QStringLiteral("en_US");
}

I18nBridge::I18nBridge(QObject* parent) : QObject(parent) {
    std::setlocale(LC_CTYPE, "");
    std::setlocale(LC_MESSAGES, "");
    bindtextdomain(kTextDomain, LOCALE_DIR);
    bind_textdomain_codeset(kTextDomain, "UTF-8");
    textdomain(kTextDomain);
    isRtl_ = (QLocale().textDirection() == Qt::RightToLeft);
}

QString I18nBridge::lookup(const QString& text) {
    if (text.isEmpty()) {
        return text;
    }
    const QByteArray utf8       = text.toUtf8();
    const char*      translated = dgettext(kTextDomain, utf8.constData());
    return QString::fromUtf8(translated);
}

QString I18nBridge::tr(const QString& text) const { // NOLINT(readability-convert-member-functions-to-static) Q_INVOKABLE must stay on the instance
    return translate(text);
}

QString I18nBridge::tr(const QString& text, int /*revision*/) const {
    return translate(text);
}

bool I18nBridge::isRtl() const {
    return isRtl_;
}

int I18nBridge::revision() const {
    return revision_;
}

void I18nBridge::setLanguage(const QString& locale) {
    language_ = locale;
    ++revision_;
    emit revisionChanged();
}

QString I18nBridge::translate(const QString& text) const {
    if (text.isEmpty() || language_ != QStringLiteral("vi_VN")) {
        return text;
    }
    return lookup(text);
}
