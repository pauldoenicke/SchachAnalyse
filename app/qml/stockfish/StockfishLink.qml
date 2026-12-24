// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Leads from the settings of the analysis to the versions of Stockfish.
ColumnLayout {
    id: root

    required property Command command

    spacing: 6

    AppText {
        Layout.fillWidth: true
        visible: StockfishVersions.offered
        text: qsTr("Stockfish %1 ist verfügbar.").arg(StockfishVersions.offered)
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    AppButton {
        Layout.fillWidth: true
        action: root.command
    }
}
