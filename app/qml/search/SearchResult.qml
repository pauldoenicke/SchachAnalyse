// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One game in the results: outcome as color, icon and text, opponent, time control and date
AbstractButton {
    id: root

    required property int index
    required property string opponent
    required property string opponentRating
    required property string outcome
    required property string result
    required property bool playsBlack
    required property string details
    required property string accuracy
    required property string variant

    // The keyboard acts on this row.
    property bool focused: false
    property bool opening: false
    readonly property bool loadable: !variant
    readonly property color outcomeColor: outcome === "win" ? Theme.win : outcome === "loss" ? Theme.loss : Theme.dim

    // The whole list is one stop for the tab key.
    focusPolicy: Qt.NoFocus
    padding: 10
    text: opponentRating ? opponent + " (" + opponentRating + ")" : opponent
    Accessible.role: Accessible.ListItem
    Accessible.name: [text, result, details, accuracy, variant].filter(part => part).join(", ")

    contentItem: RowLayout {
        spacing: 10

        Rectangle {
            Layout.alignment: Qt.AlignTop
            implicitWidth: 30
            implicitHeight: 30
            radius: 6
            color: root.outcomeColor

            Icon {
                anchors.centerIn: parent
                size: 20
                icon: "qrc:/icons/search/" + root.outcome + ".svg"
                color: Appearance.inkOn(root.outcomeColor)
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            RowLayout {
                spacing: 8

                AppText {
                    Layout.fillWidth: true
                    text: root.text
                    font.pixelSize: Theme.px(16)
                    font.weight: Font.DemiBold
                }
                // Color of the player, named in the details
                Rectangle {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 3
                    implicitWidth: 14
                    implicitHeight: 14
                    radius: 7
                    color: root.playsBlack ? Theme.blackPlayer : Theme.whitePlayer
                    border.color: Theme.dim
                }
            }
            AppText {
                Layout.fillWidth: true
                text: root.result
                font.pixelSize: Theme.px(14)
            }
            AppText {
                Layout.fillWidth: true
                text: root.details
                color: Theme.dim
                font.pixelSize: Theme.px(13)
            }
            AppText {
                Layout.fillWidth: true
                visible: text
                text: root.opening ? GameLoader.waitText || qsTr("Partie wird geladen …") : root.variant || root.accuracy
                color: root.variant ? Theme.warning : Theme.dim
                font.pixelSize: Theme.px(13)
            }
        }
    }
    background: Rectangle {
        radius: Theme.radius
        color: !root.loadable ? "transparent" : root.hovered || root.down ? Theme.hovered : Theme.raised
        border.color: root.focused ? Theme.focus : root.loadable ? "transparent" : Theme.line
        border.width: root.focused ? 3 : 1
    }
}
