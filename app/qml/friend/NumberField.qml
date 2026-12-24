// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Name and field for a whole number
ColumnLayout {
    id: root

    property string label
    property int smallest: 0
    property int largest: 100
    property int initial: 0
    // -1 if there is no such number in the field
    readonly property int value: field.acceptableInput ? parseInt(field.text) : -1

    spacing: 4

    AppText {
        Layout.fillWidth: true
        text: root.label
        font.pixelSize: Theme.px(14)
    }
    AppTextField {
        id: field

        Layout.fillWidth: true
        text: root.initial
        inputMethodHints: Qt.ImhDigitsOnly
        validator: IntValidator { bottom: root.smallest; top: root.largest }
        Accessible.name: root.label
    }
}
