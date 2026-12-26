// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Changes the filter. On a phone the sheet is at the bottom, within reach of the thumb.
WindowPopup {
    id: root

    property bool atBottom: false

    function apply() {
        if (PlayerSearch.applyFilter())
            close();
    }

    y: space.y + (atBottom ? space.height - height : (space.height - height) / 2)
    width: Math.min(atBottom ? Theme.px(640) : Theme.px(460), space.width - (atBottom ? 0 : 24))
    height: Math.min(implicitHeight, space.height - 24)
    padding: 0

    background: Item {
        Rectangle {
            width: parent.width
            // Down to the edge of the display, below the bar of the system
            height: parent.height + (root.atBottom ? root.coveredBottom + radius : 0)
            color: Theme.panel
            border.color: Theme.line
            radius: 12
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Escape and the back button of Android
        Keys.onEscapePressed: root.close()
        Keys.onBackPressed: root.close()

        ScrollPage {
            id: page

            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: contentHeight
            title: qsTr("Partien filtern")
            canGoBack: true
            backText: qsTr("Zurück ohne Änderung")
            onBack: root.close()

            AppText {
                Layout.fillWidth: true
                text: qsTr("Gegner")
                font.weight: Font.DemiBold
            }
            AppTextField {
                Layout.fillWidth: true
                text: PlayerSearch.draft.opponent
                placeholderText: qsTr("Name oder Teil davon")
                Accessible.name: qsTr("Gegner")
                onTextEdited: PlayerSearch.draft.opponent = text
                onAccepted: root.apply()
            }

            Repeater {
                id: groups

                // The number of groups is fixed, so that the buttons survive a change of the values.
                model: PlayerSearch.draft.groups.length

                ColumnLayout {
                    id: group

                    required property int index
                    readonly property var values: PlayerSearch.draft.groups[index]

                    Layout.fillWidth: true
                    spacing: 6

                    AppText {
                        Layout.fillWidth: true
                        text: group.values.title
                        font.weight: Font.DemiBold
                    }
                    Flow {
                        id: options

                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: group.values.options.length

                            FilterOption {
                                required property int index
                                readonly property var option: group.values.options[index]

                                width: Math.min(implicitWidth, options.width)
                                text: option.text
                                chosen: option.chosen
                                onClicked: PlayerSearch.draft.toggle(group.index, option.flag)
                            }
                        }
                    }
                }
            }

            AppText {
                Layout.fillWidth: true
                text: qsTr("Zeitraum")
                font.weight: Font.DemiBold
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6

                AppButton {
                    text: qsTr("30 Tage")
                    Accessible.name: qsTr("Letzte 30 Tage")
                    onClicked: PlayerSearch.draft.showLastDays(30)
                }
                AppButton {
                    text: qsTr("1 Jahr")
                    Accessible.name: qsTr("Letztes Jahr bis heute")
                    onClicked: PlayerSearch.draft.showLastDays(365)
                }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: page.width < Theme.px(320) ? 1 : 2
                uniformCellWidths: true
                columnSpacing: 8

                AppTextField {
                    Layout.fillWidth: true
                    text: PlayerSearch.draft.from
                    placeholderText: qsTr("von TT.MM.JJJJ")
                    inputMethodHints: Qt.ImhPreferNumbers
                    Accessible.name: qsTr("Erster Tag")
                    onTextEdited: PlayerSearch.draft.from = text
                    onAccepted: root.apply()
                }
                AppTextField {
                    Layout.fillWidth: true
                    text: PlayerSearch.draft.to
                    placeholderText: qsTr("bis TT.MM.JJJJ")
                    inputMethodHints: Qt.ImhPreferNumbers
                    Accessible.name: qsTr("Letzter Tag")
                    onTextEdited: PlayerSearch.draft.to = text
                    onAccepted: root.apply()
                }
            }
        }

        AppText {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 4
            visible: text
            text: PlayerSearch.draft.problem
            color: Theme.warning
            font.pixelSize: Theme.px(14)
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.topMargin: 8
            columns: page.width < Theme.px(220) ? 1 : 2
            columnSpacing: 8
            rowSpacing: 8
            uniformCellWidths: true

            AppButton {
                Layout.fillWidth: true
                text: qsTr("Leeren")
                Accessible.name: qsTr("Alle Angaben leeren")
                onClicked: PlayerSearch.draft.clear()
            }
            AppButton {
                Layout.fillWidth: true
                primary: true
                text: qsTr("Anwenden")
                onClicked: root.apply()
            }
        }
    }
}
