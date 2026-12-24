// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The coach with everything about the move on the board. Its height does not depend on the length of the text, so
// that the controls below stay in place.
RowLayout {
    id: root

    spacing: 12

    Image {
        Layout.alignment: Qt.AlignBottom
        Layout.preferredWidth: 60
        Layout.preferredHeight: 74
        visible: root.width >= Theme.px(340)
        source: "qrc:/icons/coach.svg"
        sourceSize: Qt.size(60 * Screen.devicePixelRatio, 74 * Screen.devicePixelRatio)
        Accessible.ignored: true
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: verdict.implicitHeight + bubble.anchors.topMargin + Theme.px(20) * 6 + 2 * 12
        radius: 12
        color: Theme.raised

        // Points to the coach
        Rectangle {
            x: -5
            y: parent.height - 38
            width: 14
            height: 14
            rotation: 45
            visible: root.width >= Theme.px(340)
            color: parent.color
        }
        MoveVerdict {
            id: verdict

            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
            plate: Theme.panel
        }
        CoachBubble {
            id: bubble

            anchors { left: parent.left; right: parent.right; top: verdict.bottom; bottom: parent.bottom; margins: 12; topMargin: 8; rightMargin: 6 }
        }
    }
}
