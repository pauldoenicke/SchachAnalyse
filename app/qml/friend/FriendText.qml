// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Takes the invitation or the answer of the friend, from the clipboard or typed into the field.
ColumnLayout {
    id: root

    property string label
    property string action: qsTr("Weiter")
    property bool primary: true

    function submit() {
        if (input.text)
            FriendGame.enter(input.text);
        else
            FriendGame.enterClipboard();
    }

    spacing: 8

    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.px(84)

        background: Rectangle {
            radius: Theme.radius
            color: Theme.window
            border.color: input.activeFocus ? Theme.focus : Theme.dim
            border.width: input.activeFocus ? 2 : 1
        }

        TextArea {
            id: input

            textFormat: TextEdit.PlainText
            color: Theme.ink
            selectionColor: Theme.accent
            selectedTextColor: Theme.accentInk
            placeholderText: root.label
            placeholderTextColor: Theme.dim
            font.pixelSize: Theme.px(15)
            wrapMode: TextEdit.Wrap
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            background: null
            // Otherwise the keyboard could never leave the field.
            KeyNavigation.priority: KeyNavigation.BeforeItem
            KeyNavigation.tab: submit
            Accessible.name: root.label
        }
    }
    HintText {
        warns: true
        text: FriendGame.textProblem
    }
    AppButton {
        id: submit

        Layout.fillWidth: true
        primary: root.primary
        text: input.text ? root.action : qsTr("Aus Zwischenablage einfügen")
        onClicked: root.submit()
    }

    Connections {
        target: FriendGame

        // It was taken, wherever it came from. A useless text stays, so that it can be corrected.
        function onTextEntered() {
            if (!FriendGame.textProblem && !FriendGame.problem && !FriendGame.decisionNeeded)
                input.clear();
        }
    }
}
