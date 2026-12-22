// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// One of several options with a small preview.
AbstractButton {
    id: control

    property bool chosen: false
    property alias preview: picture.data
    property real previewWidth: 56
    property real previewHeight: 56

    implicitWidth: Math.max(88, previewWidth + 12, label.implicitWidth + 16)
    implicitHeight: picture.height + label.implicitHeight + 16
    font.pixelSize: Theme.px(13)
    font.weight: Font.DemiBold
    Accessible.role: Accessible.RadioButton
    Accessible.checked: chosen

    contentItem: Item {
        Item {
            id: picture

            anchors.horizontalCenter: parent.horizontalCenter
            y: 6
            width: control.previewWidth
            height: control.previewHeight
        }
        AppText {
            id: label

            anchors { horizontalCenter: parent.horizontalCenter; top: picture.bottom; topMargin: 4 }
            text: control.text
            font: control.font
            wrapMode: Text.NoWrap
        }
        // Not only the color of the border shows the choice.
        Rectangle {
            anchors { right: parent.right; top: parent.top; margins: 4 }
            visible: control.chosen
            width: 18
            height: 18
            radius: 9
            color: Theme.accent

            Icon {
                anchors.centerIn: parent
                icon: "qrc:/icons/controls/check.svg"
                size: 14
                color: Theme.accentInk
            }
        }
    }
    background: Rectangle {
        radius: Theme.radius
        color: control.hovered ? Theme.hovered : Theme.raised
        border.color: control.chosen ? Theme.accentLine : "transparent"
        border.width: 2

        FocusRing { target: control }
    }
}
