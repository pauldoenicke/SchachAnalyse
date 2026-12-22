// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Name of a color and a button that shows and changes it.
RowLayout {
    id: root

    required property string label
    required property color color

    signal requested

    AppText {
        Layout.fillWidth: true
        text: root.label
        font.weight: Font.DemiBold
    }
    AbstractButton {
        id: button

        implicitWidth: 60
        implicitHeight: Theme.touchSize
        Accessible.name: qsTr("%1 ändern").arg(root.label)
        ToolTip.visible: hovered
        ToolTip.delay: 600
        ToolTip.text: Accessible.name

        background: Rectangle {
            radius: Theme.radius
            color: root.color
            border.color: Theme.dim

            FocusRing { target: button }
        }
        onClicked: root.requested()
    }
}
