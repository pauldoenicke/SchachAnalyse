// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Way to the games that did not come back at an earlier start. Only phones ever have some.
ColumnLayout {
    id: root

    // Only read when somebody looks, because these files may be the reason why the app could not start.
    readonly property string games: visible ? SessionKeeper.gamesIn(SessionKeeper.filesAside) : ""
    // Otherwise there may be games that nobody knows about, so nothing suggests to delete them.
    readonly property bool readable: !visible || SessionKeeper.canRead(SessionKeeper.filesAside)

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
        text: root.games ? root.readable ? qsTr("Sie ließen sich bei einem früheren Start nicht ganz wiederherstellen.")
                                         : qsTr("Einige lassen sich gerade nicht lesen. Versuche es später noch einmal.")
            : root.readable ? qsTr("Darin wurde keine Partie gefunden, wahrscheinlich ist die Datei beschädigt. Du kannst sie löschen.")
                            : qsTr("Sie lassen sich gerade nicht lesen. Versuche es später noch einmal.")
    }
    AppButton {
        Layout.fillWidth: true
        visible: root.games
        text: qsTr("Aufgehobene Partien öffnen")
        onClicked: GameLoader.loadUnsaved(root.games)
    }
    AppButton {
        Layout.fillWidth: true
        visible: root.readable
        text: qsTr("Aufgehobene Partien löschen …")
        onClicked: root.deletionRequested()
    }
}
