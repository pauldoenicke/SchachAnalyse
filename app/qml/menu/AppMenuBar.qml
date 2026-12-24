// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// macOS shows this menu at the top of the screen, all others in the window.
MenuBar {
    id: root

    required property Commands commands
    readonly property bool open: menus.some(menu => menu.visible)

    padding: 2
    leftPadding: 8

    readonly property AppMenu analysisMenu: AppMenu {
        title: qsTr("Analyse")

        AppMenuItem { command: root.commands.analyze }
        AppMenuItem { command: root.commands.keyMove }

        MenuSeparator {}
        AppMenuItem { command: root.commands.bestMove }
        AppMenuItem { command: root.commands.lines }
        AppMenuItem { command: root.commands.bar }

        MenuSeparator {}
        AppMenuItem { command: root.commands.analysisSettings }
        AppMenuItem {
            command: root.commands.stockfish
            visible: root.commands.canAddEngines
            height: visible ? implicitHeight : 0
        }
    }

    // During a game against a friend there is no such menu.
    function updateAnalysisMenu() {
        const shown = menuAt(2) === analysisMenu;
        if (GameAnalysis.locked && shown)
            takeMenu(2);
        else if (!GameAnalysis.locked && !shown)
            insertMenu(2, analysisMenu);
    }

    Component.onCompleted: updateAnalysisMenu()

    Connections {
        target: GameAnalysis

        function onLockedChanged() {
            root.updateAnalysisMenu();
        }
    }

    background: Rectangle {
        implicitHeight: 36
        color: Theme.side

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.line
        }
    }
    delegate: MenuBarItem {
        id: item

        implicitHeight: Math.max(32, label.implicitHeight + 8)
        padding: 0
        contentItem: AppText {
            id: label

            text: item.text
            font.pixelSize: Theme.px(14)
            leftPadding: 12
            rightPadding: 12
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.NoWrap
        }
        background: Rectangle {
            radius: 6
            color: item.highlighted || item.hovered ? Theme.raised : "transparent"
        }
    }

    AppMenu {
        title: qsTr("Datei")

        AppMenuItem { command: root.commands.newGame }
        AppMenuItem { command: root.commands.open }
        AppMenuItem { command: root.commands.input }
        AppMenuItem { command: root.commands.paste }

        MenuSeparator {}
        AppMenuItem { command: root.commands.results }
        AppMenuItem { command: root.commands.filter }

        MenuSeparator {}
        AppMenuItem { command: root.commands.save }
        AppMenuItem { command: root.commands.copy }

        MenuSeparator {}
        AppMenuItem { command: root.commands.quit }
    }
    AppMenu {
        title: qsTr("Partie")

        AppMenuItem { command: root.commands.toStart }
        AppMenuItem { command: root.commands.back }
        AppMenuItem { command: root.commands.forward }
        AppMenuItem { command: root.commands.toEnd }
    }
    AppMenu {
        title: qsTr("Ansicht")

        AppMenuItem { command: root.commands.flip }
        AppMenuItem { command: root.commands.draw }
        AppMenuItem { command: root.commands.fullScreen }

        MenuSeparator {}
        AppMenuItem { command: root.commands.appearance }
    }
}
