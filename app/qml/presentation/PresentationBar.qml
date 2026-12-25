// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Who leads the presentation, and whether the own board follows. In view as long as it runs, and afterwards with
// the reason why it has ended. With large text on a phone, the buttons below the status scroll.
Rectangle {
    id: root

    required property Commands commands
    readonly property bool needed: Presentation.active || Presentation.note !== ""
    // Leaves enough of the window to the rest. Depends on nothing that depends on the bar.
    readonly property real largestHeight: Math.max(2 * Theme.touchSize + 40, (Window.height > 0 ? Window.height : 800) * 0.3)
    readonly property real padding: 10

    visible: needed
    // The note after the end is closed by the user, so it may take what it needs.
    implicitHeight: Math.min(top.implicitHeight + (more.visible ? more.contentHeight + column.spacing : 0) + 2 * padding,
                             Presentation.active ? largestHeight : Infinity)
    radius: Theme.radius
    color: Theme.raised
    border.color: Presentation.active ? Theme.accentLine : Theme.line
    border.width: 2

    ColumnLayout {
        id: column

        anchors { fill: parent; margins: root.padding }
        spacing: 6

        RowLayout {
            id: top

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
        ScrollColumn {
            id: more

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: Presentation.active
            spacing: 6

            // For example while the leader's app is in the background
            AppText {
                Layout.fillWidth: true
                visible: text !== ""
                text: Presentation.note
                color: Theme.dim
                font.pixelSize: Theme.px(14)
            }
            Flow {
                id: buttons

                Layout.fillWidth: true
                spacing: 6

                AppButton {
                    width: Math.min(implicitWidth, buttons.width)
                    primary: Presentation.role !== Presentation.Leading
                    action: root.commands.steer
                    onActiveFocusChanged: if (activeFocus) more.reveal(this)
                }
                AppButton {
                    width: Math.min(implicitWidth, buttons.width)
                    visible: [Presentation.Following, Presentation.LookingAround].includes(Presentation.role)
                    action: root.commands.lookAround
                    onActiveFocusChanged: if (activeFocus) more.reveal(this)
                }
                AppButton {
                    width: Math.min(implicitWidth, buttons.width)
                    text: qsTr("Beenden")
                    enabled: root.commands.endPresentation.enabled
                    onClicked: root.commands.endPresentation.trigger()
                    onActiveFocusChanged: if (activeFocus) more.reveal(this)
                    Accessible.name: root.commands.endPresentation.text
                }
            }
        }
    }
}
