// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Colors for marking squares and drawing arrows without a right mouse button.
ColumnLayout {
    id: root

    property int color: 0
    property bool showHint: true

    spacing: 8

    RowLayout {
        spacing: 8
        uniformCellSizes: true

        Repeater {
            model: Theme.drawing

            IconButton {
                id: swatch

                required property color modelData
                required property int index

                Layout.fillWidth: true
                text: Theme.drawingNames[index]
                checkable: true
                checked: root.color === index
                ink: Appearance.inkOn(modelData)
                icon.source: checked ? "qrc:/icons/controls/check.svg" : ""
                background: Rectangle {
                    radius: Theme.radius
                    color: swatch.modelData

                    FocusRing { target: swatch }
                }
                onClicked: {
                    root.color = index;
                    checked = Qt.binding(() => root.color === index);
                }
            }
        }
        IconButton {
            Layout.fillWidth: true
            text: qsTr("Alle Markierungen löschen")
            icon.source: "qrc:/icons/drawing/clear.svg"
            enabled: !GameSession.drawing.empty
            onClicked: GameSession.drawing.clear()
        }
    }
    AppText {
        Layout.fillWidth: true
        visible: root.showHint
        text: qsTr("Tippen markiert ein Feld, Ziehen zeichnet einen Pfeil.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
