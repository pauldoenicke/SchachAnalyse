// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/privacy_text.h"

#include <QCoreApplication>

QString privacyText()
{
    return QCoreApplication::translate("DirectRooms",
        "Einladung und Antwort enthalten die Internetadressen eurer Geräte. Schicke sie nur deinem Freund.");
}
