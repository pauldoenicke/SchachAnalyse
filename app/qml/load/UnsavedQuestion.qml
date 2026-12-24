// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Asks what to do with moves that would be lost.
Popup {
    id: root

    // Without a dialog for saving, the game goes to the clipboard.
    property bool canSave: true
    property bool leaving: false

    signal saveChosen
    signal discardChosen
    signal cancelChosen

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.px(420), parent.width - 24)
    height: Math.min(implicitHeight, parent.height - 24)
    modal: true
    focus: true
    padding: 20
    closePolicy: Popup.NoAutoClose
    onOpened: save.forceActiveFocus(Qt.TabFocusReason)

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.line
        radius: 12
    }

    contentItem: Flickable {
        implicitHeight: column.implicitHeight
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: contentHeight > height
        // Escape and the back button of Android
        Keys.onEscapePressed: root.cancelChosen()
        Keys.onBackPressed: root.cancelChosen()

        ColumnLayout {
            id: column

            width: parent.width
            spacing: 10

            AppText {
                Layout.fillWidth: true
                text: root.leaving ? qsTr("Vor dem Beenden speichern?") : qsTr("Eigene Züge speichern?")
                font.pixelSize: Theme.px(18)
                font.weight: Font.ExtraBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            AppText {
                Layout.fillWidth: true
                Layout.bottomMargin: 6
                text: qsTr("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren.")
                color: Theme.dim
            }
            AppButton {
                id: save

                Layout.fillWidth: true
                primary: true
                text: !root.canSave ? qsTr("PGN kopieren und weiter")
                    : GameSession.fileName ? qsTr("In „%1“ speichern").arg(GameSession.fileName) : qsTr("Speichern")
                onClicked: root.saveChosen()
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Verwerfen")
                onClicked: root.discardChosen()
            }
            AppButton {
                Layout.fillWidth: true
                text: qsTr("Abbrechen")
                onClicked: root.cancelChosen()
            }
        }
    }
}
