// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The views of the app: on the left with or without text, or at the bottom for the thumb.
Rectangle {
    id: root

    property bool atBottom: false
    property bool iconsOnly: false
    property string current
    // The view for loading shows the games of a player.
    property bool showsResults: false

    signal chosen(view: string)

    color: Theme.side
    implicitWidth: iconsOnly ? 68 : Theme.px(198)
    implicitHeight: buttons.implicitHeight + 12

    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Bereiche")

    Rectangle {
        visible: root.atBottom
        width: parent.width
        height: 1
        color: Theme.line
    }

    GridLayout {
        id: buttons

        anchors { left: parent.left; right: parent.right; top: parent.top; margins: root.atBottom ? 6 : 10 }
        columns: root.atBottom ? 4 : 1
        rowSpacing: 4
        columnSpacing: 4
        uniformCellWidths: true

        RowLayout {
            visible: !root.atBottom && !root.iconsOnly
            Layout.margins: 4
            Layout.bottomMargin: 10
            spacing: 8

            Image {
                source: "qrc:/icons/logo.svg"
                sourceSize: Qt.size(30, 30)
            }
            AppText {
                Layout.fillWidth: true
                text: "SchachAnalyse"
                font.pixelSize: Theme.px(17)
                font.weight: Font.ExtraBold
                wrapMode: Text.NoWrap
                // Wide fonts would reach beyond the bar.
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 11
            }
        }

        Repeater {
            model: [
                { view: "analysis", text: qsTr("Analyse") },
                { view: "load", text: root.showsResults ? qsTr("Partieliste") : qsTr("Partie laden") },
                { view: "friend", text: qsTr("Mit Freund") },
                { view: "appearance", text: qsTr("Aussehen") }
            ]

            NavigationButton {
                required property var modelData

                Layout.fillWidth: true
                Layout.fillHeight: root.atBottom
                text: modelData.text
                icon.source: "qrc:/icons/views/" + modelData.view + ".svg"
                current: root.current === modelData.view
                vertical: root.atBottom
                iconOnly: root.iconsOnly
                // During a game against a friend, there is nothing to analyze and nothing to load.
                enabled: !(modelData.view === "load" ? GameAnalysis.locked : modelData.view === "analysis" && FriendGame.playing)
                onClicked: root.chosen(modelData.view)
            }
        }
    }
}
