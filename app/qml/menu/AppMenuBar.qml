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
        title: qsTr("A&nalyse")

        AppMenuItem { command: root.commands.analyze }
        AppMenuItem { command: root.commands.keyMove }
        AppMenuItem { command: root.commands.betterMove }

        MenuSeparator {}
        AppMenuItem { command: root.commands.bestMove }
        AppMenuItem { command: root.commands.lines }
        AppMenuItem { command: root.commands.bar }

        MenuSeparator {}
        AppMenuItem { command: root.commands.coach }
        AppMenuItem { command: root.commands.moves }
        AppMenuItem { command: root.commands.overview }

        MenuSeparator {}
        AppMenuItem { command: root.commands.analysisSettings }
        AppMenuItem { command: root.commands.stockfish }
    }

    // During a game against a friend there is no such menu.
    function updateAnalysisMenu() {
        const shown = menuAt(2) === analysisMenu;
        if (GameAnalysis.locked && shown)
            takeMenu(2);
        else if (!GameAnalysis.locked && !shown)
            insertMenu(2, analysisMenu);
    }

    Component {
        id: recentGames

        RecentGamesMenu { commands: root.commands }
    }

    Component.onCompleted: {
        updateAnalysisMenu();
        if (commands.desktop)
            fileMenu.insertMenu(2, recentGames.createObject(root) as RecentGamesMenu);
    }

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

            text: KeyNames.withoutMark(item.text)
            // All menus fit into the narrowest window, also with large text.
            font.pixelSize: Math.min(Theme.px(14), root.width / 26)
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
        id: fileMenu

        title: qsTr("&Datei")
        onAboutToShow: if (root.commands.desktop) RecentGames.refresh()

        AppMenuItem { command: root.commands.newGame }
        AppMenuItem { command: root.commands.open }
        AppMenuItem { command: root.commands.input }
        AppMenuItem { command: root.commands.paste }
        AppMenuItem { command: root.commands.example }

        MenuSeparator {}
        AppMenuItem { command: root.commands.results }
        AppMenuItem { command: root.commands.filter }

        MenuSeparator {}
        AppMenuItem { command: root.commands.save }
        AppMenuItem { command: root.commands.saveAs }
        AppMenuItem { command: root.commands.copy }

        MenuSeparator {}
        AppMenuItem { command: root.commands.quit }
    }
    AppMenu {
        title: qsTr("&Partie")

        AppMenuItem { command: root.commands.toStart }
        AppMenuItem { command: root.commands.back }
        AppMenuItem { command: root.commands.forward }
        AppMenuItem { command: root.commands.toEnd }

        MenuSeparator {}
        AppMenuItem { command: root.commands.backToGame }

        MenuSeparator {}
        AppMenuItem { command: root.commands.playFriend }
        AppMenuItem { command: root.commands.copyInvitation }
        AppMenuItem { command: root.commands.offerDraw }
        AppMenuItem { command: root.commands.declineDraw }
        AppMenuItem { command: root.commands.claimDraw }
        AppMenuItem { command: root.commands.resign }
        AppMenuItem { command: root.commands.rematch }
        AppMenuItem { command: root.commands.leaveRoom }
        AppMenuItem { command: root.commands.friendSettings }

        MenuSeparator {}
        AppMenuItem { command: root.commands.present }
        AppMenuItem { command: root.commands.presentTogether }
        AppMenuItem { command: root.commands.steer }
        AppMenuItem { command: root.commands.lookAround }
        AppMenuItem { command: root.commands.endPresentation }
    }
    AppMenu {
        title: qsTr("&Ansicht")

        AppMenuItem { command: root.commands.flip }
        AppMenuItem { command: root.commands.draw }
        AppMenuItem { command: root.commands.clearDrawing }
        AppMenuItem { command: root.commands.fullScreen }

        MenuSeparator {}
        AppMenuItem { command: root.commands.appearance }
    }
}
