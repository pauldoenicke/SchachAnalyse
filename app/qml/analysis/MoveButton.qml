// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// A move that shows its position when clicked.
AbstractButton {
    id: control

    required property int node
    readonly property bool current: node === GameSession.currentNode
    property int moveClass: MoveEvaluation.Unrated

    implicitWidth: label.implicitWidth
    // Lists may be denser with a mouse than with a finger.
    implicitHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 34, label.implicitHeight)
    font.pixelSize: Theme.px(15)
    font.weight: Font.DemiBold
    Accessible.name: [text, moveClass >= 0 ? MoveClasses.names[moveClass] : "", current ? qsTr("aktueller Zug") : ""]
        .filter(part => part).join(", ")

    contentItem: AppText {
        id: label

        text: control.text
        font: control.font
        leftPadding: symbol.visible ? symbol.x + symbol.width + 5 : 6
        rightPadding: 6
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.NoWrap
        // Long moves such as Sbxd2+!? in large text on a phone
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 12

        ClassIcon {
            id: symbol

            x: 5
            anchors.verticalCenter: parent.verticalCenter
            moveClass: control.moveClass
            size: Math.max(20, Math.min(Theme.px(20), 28))
            Accessible.ignored: true
        }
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
