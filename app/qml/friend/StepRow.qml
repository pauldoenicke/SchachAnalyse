// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// One step of an instruction with its number, and below it what belongs to it.
RowLayout {
    id: root

    property int number
    property string text
    default property alias content: column.data

    Layout.fillWidth: true
    spacing: 10

    Rectangle {
        Layout.alignment: Qt.AlignTop
        implicitWidth: Theme.px(26)
        implicitHeight: implicitWidth
        radius: width / 2
        color: Theme.raised

        AppText {
            anchors.centerIn: parent
            text: root.number
            font.weight: Font.Bold
            Accessible.ignored: true
        }
    }
    ColumnLayout {
        id: column

        Layout.fillWidth: true
        spacing: 8

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: Theme.px(3)
            text: root.text
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Schritt %1: %2").arg(root.number).arg(text)
        }
    }
}
