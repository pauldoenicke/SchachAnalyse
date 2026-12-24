// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Search for a new version and its installation: what is going on and what can be done.
ColumnLayout {
    id: root

    readonly property bool failed: StockfishVersions.state === StockfishVersions.Failed

    signal installRequested

    spacing: 8

    AppText {
        Layout.fillWidth: true
        text: StockfishVersions.text
        color: root.failed ? Theme.warning : Theme.ink
        Accessible.role: root.failed ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }
    ProgressLine {
        Layout.fillWidth: true
        visible: StockfishVersions.state === StockfishVersions.Downloading
        value: StockfishVersions.progress
        Accessible.name: qsTr("Download von Stockfish")
    }
    AppText {
        Layout.fillWidth: true
        visible: text && !StockfishVersions.busy
        text: StockfishVersions.lastCheckText
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    AppButton {
        Layout.fillWidth: true
        visible: StockfishVersions.offered && !StockfishVersions.busy
        primary: true
        text: (StockfishVersions.downloadedSize ? qsTr("Download von Stockfish %1 fortsetzen …") : qsTr("Stockfish %1 laden …"))
            .arg(StockfishVersions.offered)
        onClicked: root.installRequested()
    }
    AppButton {
        Layout.fillWidth: true
        visible: !StockfishVersions.busy
        text: qsTr("Jetzt suchen")
        onClicked: StockfishVersions.check()
    }
    AppButton {
        Layout.fillWidth: true
        visible: StockfishVersions.busy && StockfishVersions.state !== StockfishVersions.Removing
        text: qsTr("Abbrechen")
        onClicked: StockfishVersions.cancel()
    }
}
