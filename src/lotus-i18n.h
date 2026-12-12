/*
 * SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/**
 * @file lotus-i18n.h
 * @brief Routes the addon's _() macro through tinygettext.
 */

#ifndef _LOTUS_I18N_H_
#define _LOTUS_I18N_H_

#include <fcitx-utils/i18n.h>

#include "common-i18n.h"

#undef _
#define _(msgid) ::lotus::i18n::translateForAddon(msgid)

#endif // _LOTUS_I18N_H_
