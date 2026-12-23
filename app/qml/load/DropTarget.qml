// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Accepts files and text dragged into the window.
DropArea {
    id: root

    onEntered: drag => drag.accepted = drag.hasUrls || drag.hasText
    onDropped: drop => {
        // A link from the browser is an address as well.
        if (drop.hasUrls && /^https?:/i.test(drop.urls[0].toString()))
            GameLoader.loadText(drop.urls[0].toString());
        else if (drop.hasUrls)
            GameLoader.loadFile(drop.urls[0]);
        else
            GameLoader.loadText(drop.text);
        drop.accept(Qt.CopyAction);
    }

    Rectangle {
        anchors { fill: parent; margins: 12 }
        visible: root.containsDrag
        color: Theme.veil
        radius: 14
        border.color: Theme.accent
        border.width: 3

        AppText {
            anchors.centerIn: parent
            width: parent.width - 32
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Partie hier ablegen")
            color: Theme.veilInk
            font.pixelSize: Theme.px(26)
            font.weight: Font.ExtraBold
        }
    }
}
