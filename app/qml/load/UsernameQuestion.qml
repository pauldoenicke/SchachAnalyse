// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Asks for one of the players of a linked game, because Chess.com does not always name them.
ScrollPage {
    id: root

    title: qsTr("Wer hat mitgespielt?")
    canGoBack: true
    backText: qsTr("Zurück zur Eingabe")
    onBack: GameLoader.cancel()
    onVisibleChanged: {
        if (visible)
            username.forceActiveFocus(Qt.OtherFocusReason);
    }

    AppText {
        Layout.fillWidth: true
        text: qsTr("Chess.com verrät nicht, wer diese Partie gespielt hat. Mit dem Benutzernamen von einem der beiden Spieler lässt sie sich finden.")
        color: Theme.dim
    }
    AppTextField {
        id: username

        Layout.fillWidth: true
        placeholderText: qsTr("Name")
        Accessible.name: qsTr("Benutzername eines Spielers")
        onTextEdited: GameLoader.dismissMessages()
        onAccepted: GameLoader.submitUsername(text)
    }
    AppText {
        Layout.fillWidth: true
        visible: text
        text: GameLoader.error
        color: Theme.warning
        font.pixelSize: Theme.px(14)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    AppButton {
        Layout.fillWidth: true
        primary: true
        text: qsTr("Partie suchen")
        onClicked: GameLoader.submitUsername(username.text)
    }
    RecentPlayers {
        Layout.fillWidth: true
        onChosen: name => GameLoader.submitUsername(name)
    }
}
