// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// How much of the history is searched, with a button to stop or go on.
ColumnLayout {
    id: root

    property bool listEmpty: false

    // An empty list explains the failure itself.
    readonly property bool needed: !(listEmpty && PlayerSearch.failed)

    spacing: 6

    Rectangle {
        Layout.fillWidth: true
        visible: PlayerSearch.loading
        implicitHeight: 4
        radius: 2
        color: Theme.line

        Rectangle {
            width: parent.width * PlayerSearch.progress
            height: parent.height
            radius: 2
            color: Theme.accentLine
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: root.width < Theme.px(300) ? 1 : 2
        columnSpacing: 10
        rowSpacing: 4

        AppText {
            Layout.fillWidth: true
            visible: text
            text: PlayerSearch.loading && GameLoader.waitText || PlayerSearch.error || PlayerSearch.progressText
            color: PlayerSearch.failed ? Theme.warning : Theme.dim
            font.pixelSize: Theme.px(13)
            Accessible.role: PlayerSearch.failed ? Accessible.AlertMessage : Accessible.StaticText
            Accessible.name: text
        }
        AppButton {
            Layout.fillWidth: root.width < Theme.px(300)
            visible: PlayerSearch.loading || PlayerSearch.canLoadMore
            text: PlayerSearch.loading ? qsTr("Abbrechen")
                : PlayerSearch.failed ? qsTr("Erneut versuchen")
                : root.listEmpty ? qsTr("Weiter suchen") : qsTr("Weitere laden")
            onClicked: {
                if (PlayerSearch.loading)
                    PlayerSearch.cancel();
                else
                    PlayerSearch.loadMore();
            }
        }
    }
}
