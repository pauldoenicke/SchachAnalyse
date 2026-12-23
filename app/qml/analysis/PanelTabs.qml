// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// Chooses what the panel shows if there is no space for everything.
Row {
    id: root

    // Each with name and text
    required property var tabs
    required property string current

    signal chosen(name: string)

    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Inhalt des Bereichs")

    Repeater {
        model: root.tabs

        AbstractButton {
            id: tab

            required property var modelData
            readonly property bool current: modelData.name === root.current

            width: root.width / root.tabs.length
            implicitHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 36, label.implicitHeight + 10)
            text: modelData.text
            Accessible.role: Accessible.PageTab
            Accessible.selected: current
            onClicked: root.chosen(modelData.name)

            contentItem: AppText {
                id: label

                text: tab.text
                color: tab.current ? Theme.ink : Theme.dim
                font.weight: tab.current ? Font.ExtraBold : Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                leftPadding: 4
                rightPadding: 4
                wrapMode: Text.NoWrap
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 11
            }
            background: Rectangle {
                radius: 5
                color: tab.hovered && !tab.current ? Theme.raised : "transparent"

                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: tab.current ? 3 : 1
                    color: tab.current ? Theme.accentLine : Theme.line
                }
                FocusRing { target: tab }
            }
        }
    }
}
