// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T

// Shows which control the keyboard acts on.
Rectangle {
    required property T.Control target

    anchors.fill: parent
    anchors.margins: -2
    visible: target.visualFocus
    color: "transparent"
    border.color: Theme.focus
    border.width: 3
    radius: Theme.radius + 2
}
