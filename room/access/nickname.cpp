// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/access/nickname.h"

#include <QList>

namespace room {

bool isNickname(const QString &name)
{
    const QList<uint> characters = name.toUcs4();
    if (!name.isValidUtf16() || characters.size() > kLongestNickname || name != name.trimmed())
        return false;
    bool visible = false;
    for (const uint character : characters) {
        switch (QChar::category(character)) {
        case QChar::Other_Control:
        case QChar::Other_Format:
        case QChar::Other_PrivateUse:
        case QChar::Other_NotAssigned:
        case QChar::Separator_Line:
        case QChar::Separator_Paragraph:
            return false;
        case QChar::Separator_Space:
        case QChar::Mark_NonSpacing:
        case QChar::Mark_SpacingCombining:
        case QChar::Mark_Enclosing:
            break;
        default:
            visible = true;
        }
    }
    return visible;
}

} // namespace room
