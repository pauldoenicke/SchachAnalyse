// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The nickname that the friend sees. The app remembers it.
ColumnLayout {
    id: root

    // Somebody wanted to go on, so a missing name is a problem now.
    property bool asked: false

    // Whether the name is fine. Otherwise it asks for another one.
    function check(): bool {
        asked = true;
        if (FriendGame.nameProblem)
            field.forceActiveFocus(Qt.OtherFocusReason);
        return !FriendGame.nameProblem;
    }

    spacing: 6

    SectionHeading { text: qsTr("Dein Spitzname") }
    AppTextField {
        id: field

        Layout.fillWidth: true
        text: FriendGame.name
        placeholderText: qsTr("Name")
        Accessible.name: qsTr("Dein Spitzname")
        onTextEdited: FriendGame.name = text
    }
    HintText {
        warns: true
        visible: text && (root.asked || FriendGame.name)
        text: FriendGame.nameProblem
    }
}
