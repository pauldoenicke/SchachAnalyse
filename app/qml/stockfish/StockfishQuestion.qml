// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Asks before a version is downloaded or removed.
WindowPopup {
    id: root

    property string title
    property string text
    property string note
    property string confirmText
    // Page with more about it, may be empty
    property string linkText
    property url link

    signal confirmed

    width: Math.min(Theme.px(440), space.width - 24)
    height: Math.min(implicitHeight, space.height - 24)
    padding: 16
    onOpened: cancel.forceActiveFocus(Qt.TabFocusReason)

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.line
        radius: 12
    }

    contentItem: ScrollColumn {
        implicitHeight: contentHeight
        // Space for the frame around the focused button
        horizontalMargin: 4
        verticalMargin: 4
        spacing: 10
        Keys.onEscapePressed: root.close()

        AppText {
            Layout.fillWidth: true
            text: root.title
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        AppText {
            Layout.fillWidth: true
            text: root.text
        }
        AppText {
            Layout.fillWidth: true
            visible: text
            text: root.note
            color: Theme.dim
            font.pixelSize: Theme.px(14)
        }
        AppButton {
            Layout.fillWidth: true
            visible: text
            text: root.linkText
            onClicked: Qt.openUrlExternally(root.link)
        }
        AppButton {
            Layout.fillWidth: true
            Layout.topMargin: 6
            primary: true
            text: root.confirmText
            onClicked: {
                root.close();
                root.confirmed();
            }
        }
        AppButton {
            id: cancel

            Layout.fillWidth: true
            text: qsTr("Abbrechen")
            onClicked: root.close()
        }
    }
}
