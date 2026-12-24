// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Setting of the direct connection: the server that helps two apps to find each other. Only directRooms() names it.
ColumnLayout {
    id: root

    function reset() {
        StunSetting.reset();
        server.text = StunSetting.server;
    }

    spacing: 12

    SectionHeading { text: qsTr("STUN-Server") }
    HintText { text: qsTr("Er sagt der App, unter welcher Adresse sie im Internet erreichbar ist. Dabei sieht er diese Adresse und die Uhrzeit, aber weder den Raum noch deinen Freund oder eure Züge.") }
    AppTextField {
        id: server

        Layout.fillWidth: true
        text: StunSetting.server
        placeholderText: qsTr("Kein Server")
        Accessible.name: qsTr("STUN-Server")
        onAccepted: save.clicked()
    }
    HintText {
        warns: true
        text: StunSetting.problem(server.text)
    }
    HintText {
        visible: !server.text.trim()
        text: qsTr("Ohne Server klappt die Verbindung fast nur im selben WLAN.")
    }
    AppButton {
        id: save

        Layout.fillWidth: true
        primary: true
        enabled: !StunSetting.problem(server.text) && server.text.trim() !== StunSetting.server
        text: qsTr("Übernehmen")
        onClicked: if (enabled) StunSetting.setServer(server.text)
    }
    AppButton {
        Layout.fillWidth: true
        enabled: StunSetting.server !== StunSetting.standard
        text: qsTr("Zurücksetzen auf %1").arg(StunSetting.standard)
        onClicked: root.reset()
    }
    HintText { text: qsTr("Die Einstellung gilt ab dem nächsten Raum.") }
}
