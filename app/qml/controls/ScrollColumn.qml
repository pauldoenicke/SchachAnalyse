// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Items below each other that scroll if they need more space.
Flickable {
    id: root

    property real horizontalMargin: 0
    property real verticalMargin: 0
    property alias spacing: column.spacing
    default property alias content: column.data

    contentHeight: column.height + 2 * verticalMargin
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.vertical: ScrollBar {}

    // Keeps the focused control visible when moving with the keyboard.
    function reveal(item: Item) {
        if (!item || !root.visible)
            return;
        let ancestor = item;
        while (ancestor && ancestor !== column)
            ancestor = ancestor.parent;
        if (!ancestor)
            return;
        const top = item.mapToItem(column, 0, 0).y + column.y;
        if (top < contentY + 8)
            contentY = Math.max(0, top - 16);
        else if (top + item.height > contentY + height - 8)
            contentY = Math.min(contentHeight - height, Math.max(0, Math.min(top - 16, top + item.height + 16 - height)));
    }

    ColumnLayout {
        id: column

        x: root.horizontalMargin
        y: root.verticalMargin
        width: root.width - 2 * root.horizontalMargin
        spacing: 12
    }

    Connections {
        target: root.Window.window

        function onActiveFocusItemChanged() {
            root.reveal(root.Window.window.activeFocusItem);
        }
    }
}
