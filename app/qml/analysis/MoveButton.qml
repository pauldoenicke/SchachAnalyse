// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// A move that shows its position when clicked.
AbstractButton {
    id: control

    required property int node
    readonly property bool current: node === GameSession.currentNode

    implicitWidth: label.implicitWidth
    // Lists may be denser with a mouse than with a finger.
    implicitHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 34, label.implicitHeight)
    font.pixelSize: Theme.px(15)
    font.weight: Font.DemiBold
    Accessible.name: current ? qsTr("%1, aktueller Zug").arg(text) : text

    contentItem: AppText {
        id: label

        text: control.text
        font: control.font
        leftPadding: 6
        rightPadding: 6
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.NoWrap
        // Long moves such as Sbxd2+!? in large text on a phone
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 12
    }
    background: Rectangle {
        radius: 5
        color: control.current || control.hovered ? Theme.raised : "transparent"
        border.color: control.current ? Theme.accentLine : "transparent"
        border.width: 2

        FocusRing { target: control }
    }
    onClicked: GameSession.goTo(node)
}
