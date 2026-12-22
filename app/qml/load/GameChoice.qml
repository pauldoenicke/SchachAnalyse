// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Lets the user pick one of several games.
ColumnLayout {
    id: root

    spacing: 10

    RowLayout {
        IconButton {
            text: qsTr("Auswahl schließen")
            icon.source: "qrc:/icons/navigation/previous.svg"
            onClicked: GameLoader.dismissChoices()
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Welche Partie? (%1)").arg(GameLoader.choices.count)
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
    }
    AppText {
        Layout.fillWidth: true
        visible: text
        text: GameLoader.error || GameLoader.notice
        color: Theme.warning
        font.pixelSize: Theme.px(14)
    }
    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        model: GameLoader.choices
        clip: true
        spacing: 6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        delegate: AppButton {
            id: choice

            required property int index
            required property string players
            required property string details

            width: ListView.view.width - 10
            text: players
            Accessible.description: details

            contentItem: Column {
                spacing: 2

                AppText {
                    width: parent.width
                    text: choice.players
                    font.weight: Font.DemiBold
                }
                AppText {
                    width: parent.width
                    text: choice.details
                    color: Theme.dim
                    font.pixelSize: Theme.px(13)
                }
            }
            onClicked: GameLoader.choose(index)
        }
    }
}
