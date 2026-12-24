// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The most important thing about a running game that needs an answer or patience. Hidden most of the time.
Rectangle {
    id: root

    required property Commands commands

    readonly property string kind: FriendGame.takenOver ? "takenOver"
        : !FriendGame.connected ? FriendGame.resigning ? "resigning" : "interrupted"
        : FriendGame.friendAway ? "away" : FriendGame.friendOffersDraw ? "offer" : FriendGame.canClaimDraw ? "claim"
        : FriendGame.drawOffered ? "offered" : FriendGame.drawDeclined ? "declined" : ""

    readonly property bool hasButton: ["offer", "claim", "takenOver"].includes(kind) || (["interrupted", "resigning", "away"].includes(kind) && FriendGame.canReconnect)
    readonly property bool warns: ["takenOver", "interrupted", "resigning", "away"].includes(kind)
    // Without space for all of it, one line says the most important, with the time first.
    readonly property bool shortened: place.height + 1 < message.implicitHeight
    readonly property string brief: {
        switch (kind) {
        case "takenOver": return qsTr("Läuft an anderer Stelle");
        case "interrupted": return qsTr("Noch %1, Verbindung weg").arg(FriendGame.waitsFor);
        case "resigning": return qsTr("Aufgabe wird noch gesendet");
        case "away": return qsTr("Noch %1, %2 ist weg").arg(FriendGame.waitsFor).arg(FriendGame.friendName);
        case "offer": return qsTr("Remis? %1 bietet es an").arg(FriendGame.friendName);
        case "claim": return qsTr("Remis ist möglich");
        case "offered": return qsTr("Remis angeboten");
        case "declined": return qsTr("Remis nicht angenommen");
        }
        return "";
    }
    // Two lines, or only one in large text, and the button
    readonly property real smallestHeight: Theme.px(Theme.scale > 1.25 ? 20 : 36) + (hasButton ? column.spacing + accept.implicitHeight : 0) + 16

    signal reconnectRequested

    visible: kind
    implicitHeight: message.implicitHeight + (hasButton ? column.spacing + accept.implicitHeight : 0) + 16
    radius: Theme.radius
    color: Theme.raised
    border.color: warns ? Theme.warning : Theme.accentLine

    ColumnLayout {
        id: column

        anchors { fill: parent; leftMargin: 10; rightMargin: 10; topMargin: 8; bottomMargin: 8 }
        spacing: 6

        Item {
            id: place

            Layout.fillWidth: true
            Layout.fillHeight: true

            AppText {
                anchors.fill: parent
                visible: root.shortened
                text: root.brief
                font.pixelSize: Theme.px(14)
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.NoWrap
                fontSizeMode: Text.Fit
                minimumPixelSize: 11
                elide: Text.ElideRight
                Accessible.ignored: true // The whole text is there for screen readers.
            }
            AppText {
                id: message

                width: parent.width
                opacity: root.shortened ? 0 : 1
                text: {
                    switch (root.kind) {
                    case "takenOver": return qsTr("Deine Partie wurde an einer anderen Stelle geöffnet und läuft dort weiter. Spiele dort zu Ende oder hole sie hierher zurück.");
                    case "interrupted": return qsTr("Die Verbindung ist unterbrochen. Dein Platz bleibt noch %1 frei.").arg(FriendGame.waitsFor);
                    case "resigning": return qsTr("Du hast aufgegeben. %1 erfährt es, sobald die Verbindung wieder da ist, spätestens in %2 endet die Partie.").arg(FriendGame.friendName).arg(FriendGame.waitsFor);
                    case "away": return qsTr("%1 ist nicht erreichbar. Die Partie wartet noch %2.").arg(FriendGame.friendName).arg(FriendGame.waitsFor);
                    case "offer": return qsTr("%1 bietet dir Remis an.").arg(FriendGame.friendName);
                    case "claim": return qsTr("Du kannst Remis beanspruchen: dreimal dieselbe Stellung oder 50 Züge ohne Bauernzug und Schlagen.");
                    case "offered": return qsTr("Du hast Remis angeboten. %1 kann annehmen oder weiterspielen.").arg(FriendGame.friendName);
                    case "declined": return qsTr("%1 hat dein Remisangebot nicht angenommen.").arg(FriendGame.friendName);
                    }
                    return "";
                }
                font.pixelSize: Theme.px(14)
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
        // The countdown changes every second, so the buttons must not depend on the text.
        RowLayout {
            Layout.fillWidth: true
            visible: root.kind === "offer"
            uniformCellSizes: true
            spacing: 8

            AppButton {
                id: accept

                Layout.fillWidth: true
                primary: true
                singleLine: true
                text: qsTr("Annehmen")
                onClicked: root.commands.offerDraw.trigger()
            }
            AppButton {
                Layout.fillWidth: true
                singleLine: true
                text: qsTr("Ablehnen")
                onClicked: root.commands.declineDraw.trigger()
            }
        }
        AppButton {
            Layout.fillWidth: true
            visible: root.kind === "claim"
            primary: true
            singleLine: true
            action: root.commands.claimDraw
        }
        AppButton {
            Layout.fillWidth: true
            visible: root.kind === "takenOver"
            primary: true
            singleLine: true
            text: qsTr("Hierher zurückholen")
            onClicked: FriendGame.takeOver()
        }
        AppButton {
            Layout.fillWidth: true
            visible: root.hasButton && ["interrupted", "resigning", "away"].includes(root.kind)
            singleLine: true
            text: qsTr("Neu verbinden …")
            onClicked: root.reconnectRequested()
        }
    }
}
