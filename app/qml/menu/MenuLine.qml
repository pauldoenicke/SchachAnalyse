// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window

// One line of a menu, also the one that leads to another menu
MenuItem {
    id: item

    property string name: KeyNames.withoutMark(text)
    // At the right end, for the shortcut
    property string hint
    // The longest entry fits into the narrowest window, also with large text.
    readonly property real textSize: Math.min(Theme.px(14), Window.width > 0 ? Window.width / 26 : Infinity)

    implicitHeight: Math.max(32, label.implicitHeight + 8)
    // Layouts round at other places than here, so there is a bit more than necessary.
    implicitWidth: Math.ceil(label.implicitWidth) + 2 + (hint ? line.spacing + shortcut.implicitWidth : 0)
        + (subMenu ? line.spacing + toSubmenu.width : 0) + leftPadding + rightPadding
    leftPadding: 10
    rightPadding: 10
    opacity: enabled ? 1 : 0.45
    indicator: null
    arrow: null

    contentItem: RowLayout {
        id: line

        spacing: 24

        AppText {
            id: label

            Layout.fillWidth: true
            text: item.name
            font.pixelSize: item.textSize
            wrapMode: Text.NoWrap
            elide: Text.ElideMiddle
        }
        AppText {
            id: shortcut

            // The name matters more.
            visible: text && label.implicitWidth + line.spacing + implicitWidth <= line.width
            text: item.hint
            color: Theme.dim
            font.pixelSize: item.textSize
            wrapMode: Text.NoWrap
        }
        Icon {
            id: toSubmenu

            visible: item.subMenu
            icon: "qrc:/icons/navigation/next.svg"
            color: Theme.dim
            size: Theme.px(16)
        }
    }
    background: Rectangle {
        radius: 5
        color: item.highlighted ? Theme.raised : "transparent"
    }
}
