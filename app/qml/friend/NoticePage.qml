// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Tells what is going on, with at most two things to do.
ScrollPage {
    id: root

    property string text
    property string action
    property string otherAction

    signal chosen
    signal otherChosen

    AppText {
        Layout.fillWidth: true
        text: root.text
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
    AppButton {
        Layout.fillWidth: true
        visible: text
        primary: true
        text: root.action
        onClicked: root.chosen()
    }
    AppButton {
        Layout.fillWidth: true
        visible: text
        text: root.otherAction
        onClicked: root.otherChosen()
    }
}
