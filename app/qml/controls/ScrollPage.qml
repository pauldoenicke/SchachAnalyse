// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Scrolling view with a title. On narrow windows it covers the board and has a way back.
Item {
    id: root

    property string title
    property bool canGoBack: false
    property string backText: qsTr("Zurück zum Brett")
    default property alias content: column.data
    readonly property alias contentHeight: flickable.contentHeight

    signal back

    Flickable {
        id: flickable

        anchors.fill: parent
        contentHeight: column.height + 32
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

            x: 16
            y: 14
            width: flickable.width - 32
            spacing: 12

            RowLayout {
                spacing: 4

                IconButton {
                    visible: root.canGoBack
                    text: root.backText
                    icon.source: "qrc:/icons/navigation/previous.svg"
                    onClicked: root.back()
                }
                AppText {
                    Layout.fillWidth: true
                    text: root.title
                    font.pixelSize: Theme.px(18)
                    font.weight: Font.ExtraBold
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
            }
        }
    }

    Connections {
        target: root.Window.window

        function onActiveFocusItemChanged() {
            flickable.reveal(root.Window.window.activeFocusItem);
        }
    }
}
