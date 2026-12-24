// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Explains something on a page, or says what went wrong there.
AppText {
    property bool warns: false

    Layout.fillWidth: true
    visible: text
    color: warns ? Theme.warning : Theme.dim
    font.pixelSize: Theme.px(14)
    Accessible.role: warns ? Accessible.AlertMessage : Accessible.StaticText
    Accessible.name: text
}
