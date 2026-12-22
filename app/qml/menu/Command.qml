// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick.Controls.Basic

// Action that shows its shortcut in the menu even while the shortcut is switched off.
Action {
    required property var keys
    property bool listening: true

    shortcut: listening ? keys : ""
}
