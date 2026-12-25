// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Who leads the presentation, and whether the own board follows. In view as long as it runs, and afterwards with
// the reason why it has ended. The buttons stay in one row below the text, which scrolls with large text on a phone.
Rectangle {
    id: root

    required property Commands commands
    // Never during a game against a friend
    readonly property bool needed: (Presentation.active || Presentation.note !== "") && !FriendGame.playing
    // Leaves enough of the window to the rest. Depends on nothing that depends on the bar.
    readonly property real largestHeight: Math.max(2 * Theme.touchSize + 40, (Window.height > 0 ? Window.height : 800) * 0.25)
    readonly property real padding: 8

    visible: needed
    // The note after the end is closed by the user, so it may take what it needs.
    implicitHeight: Math.min(texts.contentHeight + (buttons.visible ? buttons.implicitHeight + column.spacing : 0) + 2 * padding,
                             Presentation.active ? largestHeight : Infinity)
    radius: Theme.radius
    color: Theme.panel
    border.color: Presentation.active ? Theme.accentLine : Theme.line
    border.width: 2

    ColumnLayout {
        id: column

        anchors { fill: parent; margins: root.padding }
        spacing: 6

        ScrollColumn {
            id: texts

            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                AppText {
                    Layout.fillWidth: true
                    visible: Presentation.active
                    text: Presentation.status
                    font.pixelSize: Theme.px(15)
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
                AppText {
                    Layout.fillWidth: true
                    visible: !Presentation.active
                    text: Presentation.note
                    font.pixelSize: Theme.px(14)
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
                IconButton {
                    Layout.alignment: Qt.AlignTop
                    visible: !Presentation.active
                    text: qsTr("Meldung schließen")
                    icon.source: "qrc:/icons/controls/close.svg"
                    background: null
                    onClicked: Presentation.dismissNote()
                }
            }
            // For example while the leader's app is in the background
            AppText {
                Layout.fillWidth: true
                visible: Presentation.active && text !== ""
                text: Presentation.note
                color: Theme.dim
                font.pixelSize: Theme.px(14)
            }
        }
        // Short labels, so that all of them fit next to each other on a phone. The full name is read out.
        RowLayout {
            id: buttons

            Layout.fillWidth: true
            visible: Presentation.active
            spacing: 6

            BarButton {
                primary: Presentation.role !== Presentation.Leading
                command: root.commands.steer
                text: Presentation.role === Presentation.Leading ? qsTr("Übergeben") : qsTr("Übernehmen")
            }
            BarButton {
                visible: [Presentation.Following, Presentation.LookingAround].includes(Presentation.role)
                command: root.commands.lookAround
                text: Presentation.role === Presentation.LookingAround ? qsTr("Folgen") : qsTr("Umsehen")
            }
            BarButton {
                command: root.commands.endPresentation
                text: qsTr("Beenden")
            }
        }
    }

    component BarButton: AppButton {
        required property Command command

        Layout.fillWidth: true
        Layout.preferredWidth: implicitWidth
        Layout.minimumWidth: Theme.touchSize
        singleLine: true
        outlined: true
        horizontalPadding: 6
        enabled: command.enabled
        onClicked: command.trigger()
        Accessible.name: command.text
        ToolTip.visible: hovered && !Theme.touchLayout
        ToolTip.text: command.text
        ToolTip.delay: 600
    }
}
