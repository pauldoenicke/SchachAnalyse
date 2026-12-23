// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Opens the sheet with all filters and tells how many are active.
AppButton {
    id: control

    readonly property int count: PlayerSearch.filterCount

    text: count > 0 ? qsTr("Filter (%1)").arg(count) : qsTr("Filter")
    primary: count > 0
    Accessible.name: count > 0 ? qsTr("Alle Filter, aktiv: %1").arg(count) : qsTr("Alle Filter")

    contentItem: RowLayout {
        spacing: 6

        Icon {
            icon: "qrc:/icons/search/filter.svg"
            size: 20
            color: control.ink
        }
        AppText {
            text: control.text
            font: control.font
            color: control.ink
            wrapMode: Text.NoWrap
        }
    }
}
