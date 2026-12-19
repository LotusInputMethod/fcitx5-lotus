/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef LOTUS_SETTINGS_I18N_BRIDGE_H
#define LOTUS_SETTINGS_I18N_BRIDGE_H

#include <QObject>
#include <QString>
#include <QVariantMap>

/**
 * @brief Exposes gettext translations and text direction to QML.
 */
class I18nBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isRtl READ isRtl CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

  public:
    explicit I18nBridge(QObject* parent = nullptr);

    /**
     * @brief Translates an English msgid string for the active interface language.
     */
    Q_INVOKABLE [[nodiscard]] QString tr(const QString& text) const;

    /**
     * @brief Translates a msgid; the revision argument makes QML bindings depend on revisionChanged().
     */
    Q_INVOKABLE [[nodiscard]] QString tr(const QString& text, int revision) const;

    /**
     * @brief Translates a msgid without an object; used by main() and tests.
     */
    [[nodiscard]] static QString lookup(const QString& text);

    /**
     * @brief Returns true when the active locale uses right-to-left layout.
     */
    [[nodiscard]] bool isRtl() const;

    /**
     * @brief Reads the translation revision, bumped on every language change.
     */
    [[nodiscard]] int revision() const;

    /**
     * @brief Selects the interface language and refreshes every QML string binding.
     * @param vietnamese True for Vietnamese, false for English.
     */
    void setLanguage(bool vietnamese);

  signals:
    void revisionChanged();

  private:
    bool isRtl_    = false;
    int  revision_ = 0;
};

/**
 * @brief Reads the InterfaceLanguage value, defaulting to Vietnamese when the key is absent.
 * @param values Addon config values returned by LotusDBusClient::getConfig().
 * @return True when the interface language is Vietnamese.
 */
[[nodiscard]] bool interfaceLanguageIsVietnamese(const QVariantMap& values);

#endif // LOTUS_SETTINGS_I18N_BRIDGE_H
