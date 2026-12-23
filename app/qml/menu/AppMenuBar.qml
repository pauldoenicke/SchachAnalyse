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
