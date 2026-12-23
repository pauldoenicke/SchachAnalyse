// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The most common filters, always in view above the list. They take effect at once.
Item {
    id: root

    // One line that is swiped sideways, instead of several
    property bool oneLine: false

    // Without waiting for a pause in typing
    function submit() {
        pause.stop();
        if (field.text.trim() !== PlayerSearch.opponent)
            PlayerSearch.opponent = field.text;
    }

    component Choice: FilterOption {
        id: choice

        required property int index
        readonly property var option: PlayerSearch.quickFilters[index]

        horizontalPadding: 11
        font.pixelSize: Theme.px(14)
        text: option.text
        chosen: option.chosen
        onClicked: PlayerSearch.toggleFilter(option.group, option.flag)
        onActiveFocusChanged: {
            if (activeFocus)
                line.reveal(choice);
        }
    }
    component ClearButton: IconButton {
        id: clearButton

        visible: PlayerSearch.filterCount > 0
        text: qsTr("Alle Filter entfernen")
        icon.source: "qrc:/icons/controls/close.svg"
        onClicked: {
            pause.stop();
            field.clear();
            PlayerSearch.clearFilter();
        }
        onActiveFocusChanged: {
            if (activeFocus)
                line.reveal(clearButton);
        }
    }

    // Fixed numbers, so that the buttons keep the focus while the values change.
    readonly property int count: PlayerSearch.quickFilters.length

    implicitHeight: oneLine ? line.contentHeight : wide.implicitHeight

    Timer {
        id: pause

        interval: 350
        onTriggered: root.submit()
    }
    Connections {
        target: PlayerSearch

        // Another place has changed the filter, for example the sheet.
        function onChanged() {
            if (!pause.running && field.text.trim() !== PlayerSearch.opponent)
                field.text = PlayerSearch.opponent;
        }
    }

    ColumnLayout {
        id: wide

        width: parent.width
        visible: !root.oneLine
        spacing: 6

        Item {
            id: ownLine

            Layout.fillWidth: true
            implicitHeight: field.implicitHeight
        }
        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: root.oneLine ? 0 : root.count

                Choice {}
            }
            ClearButton {}
        }
    }
    Flickable {
        id: line

        anchors.fill: parent
        visible: root.oneLine
        contentWidth: row.width
        contentHeight: row.height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        property Item revealed

        // A check mark needs space.
        onContentWidthChanged: {
            if (revealed?.activeFocus)
                reveal(revealed);
        }

        // The keyboard also reaches what is out of sight.
        function reveal(item: Item) {
            revealed = item;
            if (!visible)
                return;
            const left = item.mapToItem(contentItem, 0, 0).x;
            if (left < contentX)
                contentX = Math.max(0, left - 24);
            else if (left + item.width > contentX + width)
                contentX = Math.min(contentWidth - width, left + item.width + 24 - width);
        }

        Row {
            id: row

            spacing: 6

            Item {
                id: inLine

                width: Math.min(Theme.px(150), line.width * 0.45)
                height: field.implicitHeight
            }
            Repeater {
                model: root.oneLine ? root.count : 0

                Choice {}
            }
            ClearButton {}
        }
    }

    AppTextField {
        id: field

        objectName: "opponent"
        parent: root.oneLine ? inLine : ownLine
        width: parent.width
        text: PlayerSearch.opponent
        placeholderText: qsTr("Gegner")
        Accessible.name: qsTr("Nach Gegner filtern")
        onTextEdited: pause.restart()
        onAccepted: root.submit()
        onActiveFocusChanged: {
            if (activeFocus)
                line.reveal(field);
            else if (pause.running)
                root.submit();
        }
    }
}
