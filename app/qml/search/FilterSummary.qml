// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The active filters in one line, with a button that removes all of them.
RowLayout {
    id: root

    signal editRequested

    visible: PlayerSearch.filters.length > 0
    spacing: 4

    AppButton {
        id: edit

        Layout.fillWidth: true
        text: PlayerSearch.filters.join("\u00a0· ")
        Accessible.name: qsTr("Filter ändern: %1").arg(text)
        onClicked: root.editRequested()

        contentItem: AppText {
            text: edit.text
            font.pixelSize: Theme.px(14)
            font.weight: Font.DemiBold
            verticalAlignment: Text.AlignVCenter
        }
    }
    IconButton {
        Layout.fillHeight: true
        text: qsTr("Alle Filter entfernen")
        icon.source: "qrc:/icons/controls/close.svg"
        onClicked: PlayerSearch.clearFilter()
    }
}
