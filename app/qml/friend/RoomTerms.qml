// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// What the creator of a room decides: time control, color and fair play checks
ColumnLayout {
    id: root

    // Index of the last one, whose times are typed
    readonly property bool own: chosen === controls.length
    readonly property int seconds: own ? minutes.value * 60 : controls[chosen].minutes * 60
    readonly property int increment: own ? added.value : controls[chosen].increment
    readonly property bool valid: !own || (minutes.value >= 0 && added.value >= 0)
    property int color: FriendGame.AnyColor
    property alias fairPlayChecks: checks.checked

    property int chosen: 4
    readonly property var controls: [
        { minutes: 0, increment: 0 },
        { minutes: 3, increment: 2 },
        { minutes: 5, increment: 0 },
        { minutes: 5, increment: 3 },
        { minutes: 10, increment: 0 },
        { minutes: 15, increment: 10 },
        { minutes: 30, increment: 0 }
    ]

    function nameOf(control: var): string {
        if (control.minutes === 0)
            return qsTr("Ohne Uhr");
        return control.increment > 0 ? qsTr("%1 min + %2 s").arg(control.minutes).arg(control.increment)
                                     : qsTr("%1 min").arg(control.minutes);
    }

    spacing: 8

    SectionHeading { text: qsTr("Bedenkzeit") }
    Flow {
        Layout.fillWidth: true
        spacing: 8

        Repeater {
            model: root.controls

            ChoiceButton {
                required property var modelData
                required property int index

                text: root.nameOf(modelData)
                chosen: root.chosen === index
                onClicked: root.chosen = index
            }
        }
        ChoiceButton {
            text: qsTr("Eigene")
            chosen: root.own
            onClicked: root.chosen = root.controls.length
        }
    }
    GridLayout {
        Layout.fillWidth: true
        visible: root.own
        columns: root.width < Theme.px(300) ? 1 : 2
        uniformCellWidths: true
        columnSpacing: 12

        NumberField {
            id: minutes

            Layout.fillWidth: true
            label: qsTr("Minuten für jeden")
            smallest: 1
            largest: 180
            initial: 20
        }
        NumberField {
            id: added

            Layout.fillWidth: true
            label: qsTr("Sekunden pro Zug")
            largest: 180
            initial: 5
        }
    }
    HintText {
        warns: true
        visible: !root.valid
        text: qsTr("Möglich sind 1 bis 180 Minuten und dazu 0 bis 180 Sekunden pro Zug.")
    }

    SectionHeading { text: qsTr("Deine Farbe") }
    Flow {
        Layout.fillWidth: true
        spacing: 8

        Repeater {
            model: [
                { color: FriendGame.AnyColor, text: qsTr("Zufall") },
                { color: FriendGame.White, text: qsTr("Weiß") },
                { color: FriendGame.Black, text: qsTr("Schwarz") }
            ]

            ChoiceButton {
                required property var modelData

                text: modelData.text
                chosen: root.color === modelData.color
                onClicked: root.color = modelData.color
            }
        }
    }

    SwitchRow {
        id: checks

        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("Fair-Play-Prüfungen")
        checked: true
    }
    HintText { text: checks.checked ? texts.checks : texts.noChecks }

    CheckTexts { id: texts }
}
