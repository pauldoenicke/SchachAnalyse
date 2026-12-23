// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Steps through the game, turns the board and switches the drawing mode.
RowLayout {
    id: root

    required property Commands commands
    // The results of the analysis have no space next to the moves.
    property bool offersAnalysis: false

    signal analysisRequested

    spacing: width >= 7 * Theme.touchSize + 6 * 8 || !offersAnalysis ? 8 : 3
    uniformCellSizes: true

    component ControlButton: IconButton {
        Layout.fillWidth: true
    }

    ControlButton {
        action: root.commands.toStart
    }
    ControlButton {
        action: root.commands.back
        autoRepeat: true
    }
    ControlButton {
        action: root.commands.forward
        autoRepeat: true
    }
    ControlButton {
        action: root.commands.toEnd
    }
    ControlButton {
        action: root.commands.flip
    }
    ControlButton {
        action: root.commands.draw
        primary: checked
    }
    ControlButton {
        visible: root.offersAnalysis
        text: qsTr("Analyse")
        icon.source: "qrc:/icons/analysis/overview.svg"
        onClicked: root.analysisRequested()
    }
}
