// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Accepts one file or a text dragged into the window. Says why something else is not accepted.
DropArea {
    id: root

    property string problem

    // Accepted without an action, the system shows that nothing can be dropped, and the reason stays in view.
    function answer(drag: DragEvent) {
        drag.accept(problem ? Qt.IgnoreAction : Qt.CopyAction);
    }

    onEntered: drag => {
        // Browsers reveal the content only when it is dropped.
        problem = Qt.platform.os === "wasm" ? "" : GameLoader.dropProblem(drag.urls, drag.text);
        answer(drag);
    }
    onPositionChanged: drag => answer(drag)
    onDropped: drop => {
        if (problem)
            return;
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
        border.color: root.problem ? Theme.warning : Theme.accent
        border.width: 3

        Icon {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: label.top; bottomMargin: 12 }
            icon: root.problem ? "qrc:/icons/controls/close.svg" : "qrc:/icons/views/load.svg"
            color: Theme.veilInk
            size: Theme.px(44)
        }
        AppText {
            id: label

            anchors.centerIn: parent
            width: parent.width - 32
            horizontalAlignment: Text.AlignHCenter
            text: root.problem || qsTr("Partie hier ablegen")
            color: Theme.veilInk
            font.pixelSize: Theme.px(26)
            font.weight: Font.ExtraBold
        }
    }
}
