// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu/mac_menu_names.h"

MacMenuNames::MacMenuNames()
    : recognized_{
          {"Preference", tr("Aussehen", "beginning of the menu entry for the appearance")},
          {"Quit", tr("Beenden", "beginning of the menu entry for quitting")},
      },
      shown_{
          {"About %1", tr("Über %1")},
          {"Preferences...", tr("Einstellungen …")},
          {"Services", tr("Dienste")},
          {"Hide %1", tr("%1 ausblenden")},
          {"Hide Others", tr("Andere ausblenden")},
          {"Show All", tr("Alle einblenden")},
          {"Quit %1", tr("%1 beenden")},
      }
{
}

QString MacMenuNames::translate(const char *context, const char *source, const char *, int) const
{
    if (qstrcmp(context, "QCocoaMenuItem") == 0)
        return recognized_.value(source);
    if (qstrcmp(context, "MAC_APPLICATION_MENU") == 0)
        return shown_.value(source);
    return {};
}
