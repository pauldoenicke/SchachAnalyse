// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Settings for games against a friend. Those of the connection come from the way that the app uses.
ScrollPage {
    id: root

    title: qsTr("Mit Freund einstellen")

    SwitchRow {
        id: keeps

        Layout.fillWidth: true
        visible: FriendGameArchive.available
        text: qsTr("Partien automatisch sichern")
        // Read again whenever the page opens, because another window may have changed it.
        checked: root.visible && FriendGameArchive.enabled
        onToggled: FriendGameArchive.enabled = checked
    }
    HintText {
        visible: keeps.visible
        text: qsTr("Jede Partie gegen einen Freund wird nach ihrem Ende als eigene Datei auf diesem Gerät gesichert und steht unter „Zuletzt geöffnet“. Der Ordner: %1").arg(FriendGameArchive.folder)
        wrapMode: Text.Wrap
    }
    Loader {
        id: connection

        Layout.fillWidth: true
        // Like the other pages, it starts with the stored values.
        active: root.visible && FriendGame.connectionSettings.toString()
        visible: active
        source: FriendGame.connectionSettings
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("Alles auf dieser Seite zurücksetzen")
        onClicked: {
            FriendGameArchive.reset();
            // Every such component has this function.
            connection.item?.reset();
        }
    }
    HintText {
        visible: keeps.visible && !FriendGameArchive.decided
        text: qsTr("Vor dem nächsten Raum fragt die App, ob sie deine Partien sichern soll.")
    }
}
