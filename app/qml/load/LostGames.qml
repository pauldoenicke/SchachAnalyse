// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Way to the games that did not come back at an earlier start. Only phones ever have some.
ColumnLayout {
    id: root

    // Only read when somebody looks, because these files may be the reason why the app could not start.
    readonly property string games: visible ? SessionKeeper.gamesIn(SessionKeeper.filesAside) : ""

    signal deletionRequested

    visible: SessionKeeper.filesAside.length > 0
    spacing: 12

    AppText {
        Layout.fillWidth: true
        text: qsTr("Aufgehobene Partien")
        font.pixelSize: Theme.px(18)
        font.weight: Font.ExtraBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    HintText {
        text: root.games ? qsTr("Sie ließen sich bei einem früheren Start nicht ganz wiederherstellen.")
                         : qsTr("Sie sind beschädigt und lassen sich nicht öffnen. Du kannst sie nur noch löschen.")
    }
    AppButton {
        Layout.fillWidth: true
        visible: root.games
        text: qsTr("Aufgehobene Partien öffnen")
        onClicked: GameLoader.loadUnsaved(root.games)
    }
    AppButton {
        Layout.fillWidth: true
        text: qsTr("Aufgehobene Partien löschen …")
        onClicked: root.deletionRequested()
    }
}
