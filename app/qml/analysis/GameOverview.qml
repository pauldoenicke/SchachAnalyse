// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The game as a whole: accuracy, classes and opening. Before the analysis the choice of its level.
ScrollColumn {
    id: root

    required property Commands commands
    property bool showsGraph: false
    readonly property bool idle: GameAnalysis.state === GameAnalysis.Idle
    property bool choosing: false
    readonly property bool single: GameAnalysis.positionCount === 1

    component Hint: AppText {
        Layout.fillWidth: true
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    component Side: AppText {
        Layout.preferredWidth: accuracy.sideWidth
        horizontalAlignment: Text.AlignHCenter
        font.weight: Font.Bold
        wrapMode: Text.NoWrap
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 10
    }
    component Accuracy: Rectangle {
        id: box

        required property real value
        required property color ink
        readonly property string shown: value < 0 ? "–" : value.toLocaleString(Qt.locale("de_DE"), "f", 1)

        Layout.preferredWidth: accuracy.sideWidth
        implicitHeight: number.implicitHeight + 8
        radius: 6
        border.color: Theme.dim

        AppText {
            id: number

            anchors.centerIn: parent
            width: parent.width - 8
            horizontalAlignment: Text.AlignHCenter
            text: box.shown
            color: box.ink
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
        }
    }

    spacing: 6

    Loader {
        id: graph

        Layout.fillWidth: true
        active: root.visible && root.showsGraph && !root.single && GameAnalysis.evaluatedCount > 1
        visible: active
        sourceComponent: EvaluationGraph {
            implicitHeight: Theme.px(64)
            onPressedChanged: root.choosing = pressed
        }
    }

    AppText {
        Layout.fillWidth: true
        visible: !GameAnalysis.rated
        text: qsTr("Nur Bewertung")
        font.weight: Font.Bold
    }
    Hint {
        visible: !GameAnalysis.rated
        text: root.single ? qsTr("Genauigkeit, Zugklassen und Präsentieren gibt es nur für beendete Partien. Das hier ist eine einzelne Stellung.")
                          : qsTr("Genauigkeit, Zugklassen und Präsentieren gibt es nur für beendete Partien. Diese Partie ist noch offen.")
    }
    LevelChoice {
        Layout.fillWidth: true
        visible: root.idle || GameAnalysis.outdated
    }
    StartAgainButton {
        Layout.fillWidth: true
        commands: root.commands
    }
    Hint {
        visible: GameAnalysis.rated && root.idle
        text: qsTr("Die Analyse bewertet jeden Zug und berechnet die Genauigkeit beider Seiten.")
    }
    CoachText {
        Layout.fillWidth: true
        Layout.bottomMargin: 4
        visible: text
        text: Coach.summary
        words: Coach.summaryWords
    }

    RowLayout {
        id: accuracy

        readonly property real sideWidth: Math.max(Theme.touchSize, Math.min(Theme.px(76), root.width * 0.22))

        Layout.fillWidth: true
        visible: GameAnalysis.rated && !root.idle
        spacing: 4

        AppText {
            Layout.fillWidth: true
            leftPadding: 4
            text: qsTr("Genauigkeit")
            font.weight: Font.DemiBold
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
        }
        ColumnLayout {
            Layout.fillWidth: false
            spacing: 2

            Side { text: qsTr("Weiß") }
            Accuracy {
                value: GameAnalysis.whiteAccuracy
                color: Theme.barWhite
                ink: Theme.barBlackInk
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Genauigkeit von Weiß: %1").arg(shown)
            }
        }
        Item { implicitWidth: Math.min(Theme.px(24), 34) }
        ColumnLayout {
            Layout.fillWidth: false
            spacing: 2

            Side { text: qsTr("Schwarz") }
            Accuracy {
                value: GameAnalysis.blackAccuracy
                color: Theme.barBlack
                ink: Theme.barWhite
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Genauigkeit von Schwarz: %1").arg(shown)
            }
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: accuracy.visible
        spacing: 0

        Repeater {
            model: MoveClasses.sorted

            ClassRow {
                required property int modelData

                Layout.fillWidth: true
                moveClass: modelData
                sideWidth: accuracy.sideWidth
            }
        }
    }
    Hint {
        visible: GameAnalysis.openingName
        text: qsTr("Eröffnung: %1 (%2)").arg(GameAnalysis.openingName).arg(GameAnalysis.openingCode)
    }
    // Only finished games, never open ones or single positions
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 6
        visible: GameAnalysis.rated && !GameAnalysis.locked && !Presentation.active && !FriendGame.roomOpen
        action: root.commands.present
    }
    Hint {
        visible: GameAnalysis.rated && !GameAnalysis.locked && !Presentation.active && !FriendGame.roomOpen
        text: qsTr("Dein Freund sieht in seiner App dein Brett und dieselbe Analyse.")
    }
}
