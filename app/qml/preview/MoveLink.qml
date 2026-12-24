// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A move inside a text. A click plays it.
PreviewButton {
    id: control

    implicitWidth: label.implicitWidth + 2 * fingerMargin
    implicitHeight: label.implicitHeight + 2 * fingerMargin
    padding: fingerMargin
    topInset: fingerMargin
    bottomInset: fingerMargin
    leftInset: fingerMargin
    rightInset: fingerMargin
    font.pixelSize: Theme.px(15)
    font.weight: Font.Bold
    Accessible.role: Accessible.Link
    Accessible.name: text
    Accessible.description: qsTr("Spielt den Zug auf dem Brett")

    contentItem: AppText {
        id: label

        text: control.text
        font.pixelSize: control.font.pixelSize
        font.weight: control.font.weight
        font.underline: true
        wrapMode: Text.NoWrap
    }
    background: Rectangle {
        radius: 3
        color: control.hovered || control.previewed ? Theme.hovered : "transparent"

        FocusRing { target: control }
    }
    onClicked: GameSession.follow(path)
}
