// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Explains why the list is empty and what can be done about it.
ColumnLayout {
    id: root

    signal nameRequested

    spacing: 10

    AppText {
        Layout.fillWidth: true
        Layout.topMargin: 16
        text: PlayerSearch.emptyTitle
        horizontalAlignment: Text.AlignHCenter
        font.pixelSize: Theme.px(17)
        font.weight: Font.ExtraBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    AppText {
        Layout.fillWidth: true
        text: PlayerSearch.emptyText
        horizontalAlignment: Text.AlignHCenter
        color: PlayerSearch.failed ? Theme.warning : Theme.dim
        Accessible.role: PlayerSearch.failed ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }
    AppButton {
        Layout.fillWidth: true
        visible: PlayerSearch.failed && PlayerSearch.canLoadMore
        primary: true
        text: qsTr("Erneut versuchen")
        onClicked: PlayerSearch.loadMore()
    }
    AppButton {
        Layout.fillWidth: true
        visible: PlayerSearch.wrongName
        primary: true
        text: qsTr("Anderen Namen eingeben")
        onClicked: root.nameRequested()
    }
    AppButton {
        Layout.fillWidth: true
        visible: !PlayerSearch.failed && !PlayerSearch.loading && PlayerSearch.filters.length > 0
        text: qsTr("Filter zurücksetzen")
        onClicked: PlayerSearch.clearFilter()
    }
}
