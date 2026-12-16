/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "i18n_bridge.h"

#include <QLocale>

#include "common-i18n.h"

bool interfaceLanguageIsVietnamese(const QVariantMap& values) {
    const QVariant value = values.value(QStringLiteral("InterfaceLanguage"));
    if (!value.isValid() || value.isNull()) {
        return true;
    }
    if (value.toString() == QStringLiteral("English")) {
        return false;
    }
    if (value.toString() == QStringLiteral("Vietnamese")) {
        return true;
    }
    return value.toInt() != 0;
}

I18nBridge::I18nBridge(QObject* parent) : QObject(parent) {
    isRtl_ = (QLocale().textDirection() == Qt::RightToLeft);
}

QString I18nBridge::lookup(const QString& text) {
    return QString::fromStdString(lotus::i18n::translate(text.toStdString()));
}

QString I18nBridge::tr(const QString& text) const { // NOLINT(readability-convert-member-functions-to-static) Q_INVOKABLE must stay on the instance
    return lookup(text);
}

QString I18nBridge::tr(const QString& text, int /*revision*/) const { // NOLINT(readability-convert-member-functions-to-static) Q_INVOKABLE must stay on the instance
    return lookup(text);
}

bool I18nBridge::isRtl() const {
    return isRtl_;
}

int I18nBridge::revision() const {
    return revision_;
}

void I18nBridge::setLanguage(bool vietnamese) {
    lotus::i18n::setLanguage(vietnamese);
    ++revision_;
    emit revisionChanged();
}
