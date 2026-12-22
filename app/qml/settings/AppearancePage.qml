// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

// Board, pieces, colors and text size
ScrollPage {
    id: root

    property bool canChooseFolder: true
    property string importProblem

    signal importRequested
    signal resetRequested

    component Heading: AppText {
        Layout.fillWidth: true
        Layout.topMargin: 8
        font.weight: Font.Bold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component Choices: Flow {
        Layout.fillWidth: true
        spacing: 8
    }

    title: qsTr("Aussehen")

    Heading { text: qsTr("Theme") }
    AppText {
        Layout.fillWidth: true
        visible: Appearance.customized
        text: qsTr("Angepasst. Wähle „%1“ noch einmal, um das Theme wiederherzustellen.").arg(Appearance.theme.name)
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    Choices {
        id: themes

        readonly property int perRow: Math.max(1, Math.floor((width + spacing) / (120 + spacing)))

        Repeater {
            model: Appearance.themes

            ThemeTile {
                required property appTheme modelData

                width: Math.floor((themes.width + themes.spacing) / themes.perRow) - themes.spacing
                theme: modelData
                chosen: Appearance.theme.id === modelData.id
                onClicked: Appearance.applyTheme(modelData.id)
            }
        }
    }

    Heading { text: qsTr("Oberfläche") }
    Choices {
        Repeater {
            model: [
                { mode: Appearance.System, text: qsTr("Wie System") },
                { mode: Appearance.Light, text: qsTr("Hell") },
                { mode: Appearance.Dark, text: qsTr("Dunkel") }
            ]

            ChoiceButton {
                required property var modelData

                text: modelData.text
                chosen: Appearance.colorMode === modelData.mode
                onClicked: Appearance.colorMode = modelData.mode
            }
        }
    }

    Heading { text: qsTr("Textgröße") }
    Choices {
        Repeater {
            model: [100, 125, 150, 200]

            ChoiceButton {
                required property int modelData

                text: qsTr("%1 %").arg(modelData)
                chosen: Appearance.textSize === modelData
                onClicked: Appearance.textSize = modelData
            }
        }
    }

    Heading { text: qsTr("Brett") }
    Choices {
        Repeater {
            model: Theme.boards

            ChoiceTile {
                id: board

                required property var modelData

                text: modelData.text
                chosen: Qt.colorEqual(Appearance.lightSquares, modelData.light)
                    && Qt.colorEqual(Appearance.darkSquares, modelData.dark)
                preview: Grid {
                    columns: 2

                    Repeater {
                        model: [board.modelData.light, board.modelData.dark, board.modelData.dark, board.modelData.light]

                        Rectangle {
                            required property color modelData

                            width: 28
                            height: 28
                            color: modelData
                        }
                    }
                }
                onClicked: {
                    Appearance.lightSquares = modelData.light;
                    Appearance.darkSquares = modelData.dark;
                }
            }
        }
    }
    ColorRow {
        Layout.fillWidth: true
        label: qsTr("Helle Felder")
        color: Appearance.lightSquares
        onRequested: colorDialog.choose(color, chosen => Appearance.lightSquares = chosen)
    }
    ColorRow {
        Layout.fillWidth: true
        label: qsTr("Dunkle Felder")
        color: Appearance.darkSquares
        onRequested: colorDialog.choose(color, chosen => Appearance.darkSquares = chosen)
    }
    Switch {
        id: coordinates

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.touchSize, label.implicitHeight)
        padding: 0
        text: qsTr("Koordinaten")
        checked: Appearance.coordinates
        onToggled: Appearance.coordinates = checked

        contentItem: AppText {
            id: label

            text: coordinates.text
            font.weight: Font.DemiBold
            rightPadding: coordinates.indicator.width + 12
            verticalAlignment: Text.AlignVCenter
        }
        indicator: Rectangle {
            x: coordinates.width - width
            y: (coordinates.height - height) / 2
            width: 48
            height: 28
            radius: 14
            color: coordinates.checked ? Theme.accent : Theme.raised
            border.color: coordinates.checked ? Theme.accentLine : Theme.dim

            Rectangle {
                x: coordinates.checked ? parent.width - width - 4 : 4
                anchors.verticalCenter: parent.verticalCenter
                width: 20
                height: 20
                radius: 10
                color: coordinates.checked ? Theme.accentInk : Theme.dim
            }
            FocusRing { target: coordinates }
        }
    }

    Heading { text: qsTr("Figuren") }
    Choices {
        Repeater {
            model: [
                { id: "soft", text: qsTr("Weich") },
                { id: "angular", text: qsTr("Kantig") },
                { id: "imported", text: qsTr("Eigene") }
            ]

            ChoiceTile {
                id: pieces

                required property var modelData

                visible: modelData.id !== "imported" || PieceSets.hasImported
                text: modelData.text
                chosen: Appearance.pieceSet === modelData.id
                preview: Image {
                    anchors.fill: parent
                    source: "image://pieces/" + pieces.modelData.id + "/wN?" + PieceSets.revision
                    sourceSize: Qt.size(112, 112)
                }
                onClicked: Appearance.pieceSet = modelData.id
            }
        }
    }
    AppButton {
        Layout.fillWidth: true
        text: root.canChooseFolder ? qsTr("Eigenen Figurenordner wählen") : qsTr("Eigene Figuren wählen")
        onClicked: root.importRequested()
    }
    AppText {
        Layout.fillWidth: true
        text: root.importProblem || qsTr("Zwölf SVG- oder PNG-Dateien mit den Namen wK, wQ, wR, wB, wN, wP und bK, bQ, bR, bB, bN, bP.")
        color: root.importProblem ? Theme.warning : Theme.dim
        font.pixelSize: Theme.px(14)
        Accessible.role: root.importProblem ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }

    Heading { text: qsTr("Akzent") }
    ColorRow {
        Layout.fillWidth: true
        label: qsTr("Akzentfarbe")
        color: Appearance.accent
        onRequested: colorDialog.choose(color, chosen => Appearance.accent = chosen)
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("Alles zurücksetzen")
        onClicked: root.resetRequested()
    }

    ColorDialog {
        id: colorDialog

        property var apply

        function choose(current: color, callback: var) {
            selectedColor = current;
            apply = callback;
            open();
        }

        onAccepted: apply(selectedColor)
    }
}
