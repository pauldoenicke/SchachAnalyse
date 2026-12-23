// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// How thoroughly the engine searches, with the time an analysis of this game takes on this device.
Flow {
    id: root

    spacing: 8

    Repeater {
        model: [
            { level: GameAnalysis.Fast, text: qsTr("Schnell") },
            { level: GameAnalysis.Normal, text: qsTr("Normal") },
            { level: GameAnalysis.Thorough, text: qsTr("Gründlich") }
        ]

        ChoiceButton {
            required property var modelData
            readonly property int seconds: GameAnalysis.positionCount > 0 ? GameAnalysis.expectedSeconds(modelData.level) : 0

            //: Level and duration of the analysis
            text: seconds < 100 ? qsTr("%1, etwa %2 s").arg(modelData.text).arg(seconds)
                                : qsTr("%1, etwa %2 min").arg(modelData.text).arg(Math.ceil(seconds / 60))
            chosen: GameAnalysis.level === modelData.level
            onClicked: GameAnalysis.level = modelData.level
        }
    }
}
