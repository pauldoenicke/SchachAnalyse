// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One of several options that need no preview.
AppButton {
    id: control

    property bool chosen: false

    // Wraps its text instead of reaching beyond a narrow page
    implicitWidth: Math.max(Theme.touchSize, implicitContentWidth + leftPadding + rightPadding)
    width: parent ? Math.min(implicitWidth, parent.width) : implicitWidth
    primary: chosen
    icon.source: chosen ? "qrc:/icons/controls/check.svg" : ""
    Accessible.role: Accessible.RadioButton
    Accessible.checked: chosen
}
