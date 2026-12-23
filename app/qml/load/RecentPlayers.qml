// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The names searched last. Each one can be used again or forgotten.
ColumnLayout {
    id: root

    signal chosen(name: string)

    visible: PlayerSearch.recentPlayers.length > 0
    spacing: 6

    AppText {
        Layout.fillWidth: true
        text: qsTr("Zuletzt gesucht")
        font.weight: Font.DemiBold
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6

        Repeater {
            model: PlayerSearch.recentPlayers

            Row {
                id: entry

                required property string modelData

                AppButton {
                    width: Math.min(implicitWidth, root.width - forget.width)
                    text: entry.modelData
                    Accessible.description: qsTr("Partien suchen")
                    onClicked: root.chosen(entry.modelData)
                }
                IconButton {
                    id: forget

                    text: qsTr("%1 aus der Liste entfernen").arg(entry.modelData)
                    icon.source: "qrc:/icons/controls/close.svg"
                    onClicked: PlayerSearch.forgetPlayer(entry.modelData)
                }
            }
        }
    }
}
