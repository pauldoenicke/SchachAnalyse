// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Loads a game from text or file, and saves the current one.
Item {
    id: root

    required property Commands commands
    property bool canSave: true
    property alias canGoBack: page.canGoBack

    signal back

    function focusInput() {
        input.forceActiveFocus(Qt.TabFocusReason);
    }

    GameChoice {
        anchors { fill: parent; margins: 12 }
        visible: GameLoader.choices.count > 0
    }

    ScrollPage {
        id: page

        anchors.fill: parent
        visible: GameLoader.choices.count === 0
        title: qsTr("Partie laden")
        onBack: root.back()

        AppText {
            Layout.fillWidth: true
            text: qsTr("PGN oder FEN")
            font.weight: Font.DemiBold
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.px(132)

            background: Rectangle {
                radius: Theme.radius
                color: Theme.window
                border.color: input.activeFocus ? Theme.focus : Theme.dim
                border.width: input.activeFocus ? 2 : 1
            }

            TextArea {
                id: input

                textFormat: TextEdit.PlainText
                color: Theme.ink
                selectionColor: Theme.accent
                selectedTextColor: Theme.accentInk
                placeholderText: "1. e4 e5 2. Nf3 Nc6 …"
                placeholderTextColor: Theme.dim
                font.pixelSize: Theme.px(15)
                wrapMode: TextEdit.Wrap
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                background: null
                // Otherwise the keyboard could never leave the field.
                KeyNavigation.priority: KeyNavigation.BeforeItem
                KeyNavigation.tab: load
                Accessible.name: qsTr("PGN oder FEN")
                onTextChanged: GameLoader.dismissMessages()
            }
        }
        AppText {
            Layout.fillWidth: true
            text: GameLoader.error || GameLoader.describe(input.text)
            color: GameLoader.error ? Theme.warning : Theme.dim
            font.pixelSize: Theme.px(14)
            Accessible.role: GameLoader.error ? Accessible.AlertMessage : Accessible.StaticText
            Accessible.name: text
        }
        AppButton {
            id: load

            Layout.fillWidth: true
            primary: true
            text: qsTr("Laden")
            onClicked: GameLoader.loadText(input.text)
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("PGN-Datei öffnen")
            onClicked: root.commands.open.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Aus Zwischenablage laden")
            onClicked: GameLoader.loadClipboard()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Beispielpartie laden")
            onClicked: GameLoader.loadExample()
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 10
            text: qsTr("Aktuelle Partie")
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        AppButton {
            Layout.fillWidth: true
            visible: root.canSave
            text: qsTr("Als PGN speichern")
            onClicked: root.commands.save.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("PGN kopieren")
            onClicked: root.commands.copy.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Neue Partie")
            onClicked: root.commands.newGame.trigger()
        }
    }
}
