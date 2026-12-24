// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// One version on this device: choose it, read about it, remove it.
ColumnLayout {
    id: root

    required property stockfishVersion modelData
    readonly property bool chosen: AnalysisSettings.engine === modelData.id

    signal removalRequested

    spacing: 8

    ChoiceButton {
        Layout.fillWidth: true
        text: root.modelData.bundled ? qsTr("Stockfish %1, mitgeliefert").arg(root.modelData.version)
                                     : qsTr("Stockfish %1").arg(root.modelData.version)
        chosen: root.chosen
        onClicked: AnalysisSettings.engine = root.modelData.id
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8

        AppButton {
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Quellcode")
            Accessible.name: qsTr("Quellcode von Stockfish %1").arg(root.modelData.version)
            onClicked: Qt.openUrlExternally(root.modelData.source)
        }
        AppButton {
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Lizenz")
            Accessible.name: qsTr("Lizenz von Stockfish %1").arg(root.modelData.version)
            onClicked: Qt.openUrlExternally(root.modelData.license)
        }
        AppButton {
            width: Math.min(implicitWidth, parent.width)
            visible: !root.modelData.bundled
            enabled: !root.chosen && !StockfishVersions.busy
            text: qsTr("Entfernen …")
            Accessible.name: qsTr("Stockfish %1 entfernen").arg(root.modelData.version)
            onClicked: root.removalRequested()
        }
    }
    AppText {
        Layout.fillWidth: true
        // Not only the color of the button shows the choice.
        visible: root.chosen
        text: root.modelData.bundled ? qsTr("Diese Version wird verwendet.")
                                     : qsTr("Diese Version wird verwendet. Zum Entfernen wähle erst eine andere.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
