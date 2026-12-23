// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Moves of the game and the controls to step through them. On narrow windows the controls are at the bottom,
// where the thumb is.
GridLayout {
    id: root

    required property Commands commands
    property bool controlsAtBottom: false
    property bool drawingMode: false
    // Way back to the results of the search
    property bool offersResults: false
    property alias drawingColor: tools.color

    columns: 1
    rowSpacing: 10

    MessageBox {
        Layout.row: 0
        Layout.fillWidth: true
        Layout.maximumHeight: Math.max(Theme.touchSize, root.height * 0.35)
        visible: text
        text: GameLoader.notice
        onDismissed: GameLoader.dismissMessages()
    }
    AppButton {
        Layout.row: 1
        Layout.fillWidth: true
        visible: root.offersResults && root.height >= Theme.px(230)
        text: qsTr("Zurück zur Partieliste")
        onClicked: root.commands.results.trigger()
    }
    MoveControls {
        Layout.row: root.controlsAtBottom ? 5 : 2
        Layout.fillWidth: true
        commands: root.commands
    }
    DrawingTools {
        id: tools

        Layout.row: root.controlsAtBottom ? 4 : 3
        Layout.fillWidth: true
        visible: root.drawingMode
        showHint: root.height >= Theme.px(230)
    }
    MoveList {
        Layout.row: root.controlsAtBottom ? 3 : 4
        Layout.fillWidth: true
        Layout.fillHeight: true
    }
    AppText {
        Layout.row: 6
        Layout.fillWidth: true
        visible: !root.controlsAtBottom && !root.drawingMode && !Theme.touchLayout
        text: qsTr("Rechtsklick markiert ein Feld, Rechtsklick und Ziehen zeichnet einen Pfeil. Umschalt, Alt oder Strg ändern die Farbe, ein Linksklick löscht alles.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
