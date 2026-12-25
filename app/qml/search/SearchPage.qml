// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window

// The games of a player on Chess.com. The page stays alive while a game is analyzed, so the list
// keeps its position.
ColumnLayout {
    id: root

    property bool stacked: false
    property real coveredTop: 0
    property real coveredBottom: 0
    readonly property bool filterOpen: sheet.visible
    // Not enough height for permanent areas above and below the list, so they scroll with it.
    // The keyboard on the screen does not count, otherwise it would take the text field away.
    readonly property bool cramped: height + coveredBottom < Theme.px(420)
    // Row that was opened last
    property int openedRow: -1

    readonly property alias list: list

    signal back
    signal submitFilters

    function openFilter() {
        // Includes what is still being typed.
        root.submitFilters();
        PlayerSearch.editFilter();
        sheet.open();
    }
    function closeFilter() {
        sheet.close();
    }
    function openRow(row: int) {
        list.currentIndex = row;
        if (!PlayerSearch.isLoadable(row))
            return;
        openedRow = row;
        GameLoader.loadSearchResult(row);
    }

    spacing: 8
    onVisibleChanged: {
        // For example because a game has arrived
        if (visible)
            list.takeFocus();
        else
            sheet.close();
    }

    FilterSheet {
        id: sheet

        atBottom: root.stacked
        coveredTop: root.coveredTop
        coveredBottom: root.coveredBottom
        onClosed: {
            if (root.visible)
                list.takeFocus();
        }
    }

    GridLayout {
        // Large text on a phone. The heading gets a line of its own.
        readonly property bool narrow: root.width < Theme.px(280)

        Layout.fillWidth: true
        columnSpacing: 6
        rowSpacing: 4

        IconButton {
            text: qsTr("Zurück zur Eingabe")
            icon.source: "qrc:/icons/navigation/previous.svg"
            onClicked: root.back()
        }
        AppText {
            Layout.row: parent.narrow ? 1 : 0
            Layout.column: parent.narrow ? 0 : 1
            Layout.columnSpan: parent.narrow ? 3 : 1
            Layout.fillWidth: true
            wrapMode: parent.narrow ? Text.NoWrap : Text.Wrap
            fontSizeMode: parent.narrow ? Text.HorizontalFit : Text.FixedSize
            minimumPixelSize: 12
            text: qsTr("Partien von %1").arg(PlayerSearch.player)
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        FilterButton {
            Layout.row: 0
            Layout.column: 2
            Layout.alignment: Qt.AlignRight
            onClicked: root.openFilter()
        }
    }
    ProgressLine {
        Layout.fillWidth: true
        implicitHeight: 4
        // Otherwise the progress is at the end of the list, where nobody sees it.
        visible: root.cramped && PlayerSearch.loading
        value: PlayerSearch.progress
        Accessible.name: PlayerSearch.progressText
    }
    MessageBox {
        Layout.fillWidth: true
        Layout.maximumHeight: Math.max(Theme.touchSize, root.height * 0.4)
        visible: text
        text: GameLoader.error
        onDismissed: GameLoader.dismissMessages()
    }
    Loader {
        Layout.fillWidth: true
        active: !root.cramped
        visible: active
        sourceComponent: hints
    }
    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        Loader {
            id: scrollingHints

            // Scrolls with the list, but is no part of it. Otherwise the list would take the focus away while
            // somebody types a name.
            z: 1
            y: list.originY - list.contentY
            width: parent.width
            height: active ? implicitHeight : 0
            active: root.cramped
            sourceComponent: hints
        }
        ListView {
            id: list

            // Only shows the focus while the keyboard is used. The tab key that leads here is released here.
            property bool byKeyboard: false

            function takeFocus() {
                forceActiveFocus(Qt.OtherFocusReason);
            }

            anchors.fill: parent
            model: PlayerSearch.results
            clip: true
            spacing: 6
            reuseItems: true
            activeFocusOnTab: true
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Gefundene Partien")
            ScrollBar.vertical: ScrollBar {}

            onActiveFocusChanged: {
                if (!activeFocus)
                    byKeyboard = false;
            }
            Keys.onReleased: event => {
                byKeyboard = true;
                event.accepted = false;
            }
            Keys.onPressed: event => {
                byKeyboard = true;
                const page = Math.max(1, Math.floor(height / 90));
                switch (event.key) {
                case Qt.Key_Return:
                case Qt.Key_Enter:
                case Qt.Key_Space:
                    if (currentIndex >= 0)
                        root.openRow(currentIndex);
                    break;
                case Qt.Key_PageDown:
                    currentIndex = Math.min(count - 1, currentIndex + page);
                    break;
                case Qt.Key_PageUp:
                    currentIndex = Math.max(Math.min(count - 1, 0), currentIndex - page);
                    break;
                default:
                    event.accepted = false;
                    return;
                }
                event.accepted = true;
            }

            header: Column {
                property real knownHeight: 0

                // What appears above the first row must not stay out of sight.
                onHeightChanged: {
                    if (list.contentY <= 1 - knownHeight)
                        Qt.callLater(list.positionViewAtBeginning);
                    knownHeight = height;
                }
                width: list.width
                bottomPadding: 6
                spacing: 8

                // Space for the filters, which lie above the list
                Item {
                    width: parent.width
                    height: scrollingHints.height
                    visible: height > 0
                }
                EmptyResults {
                    width: parent.width
                    visible: list.count === 0
                    onNameRequested: root.back()
                }
            }
            footer: Loader {
                width: list.width
                active: root.cramped
                visible: active && item.needed
                sourceComponent: status
            }
            delegate: SearchResult {
                width: list.width - 10
                focused: ListView.isCurrentItem && list.activeFocus && list.byKeyboard
                opening: GameLoader.busy && index === root.openedRow
                onClicked: {
                    list.takeFocus();
                    list.byKeyboard = false;
                    root.openRow(index);
                }
            }
        }
    }
    Loader {
        Layout.fillWidth: true
        active: !root.cramped
        visible: active && item.needed
        sourceComponent: status
    }

    Connections {
        target: PlayerSearch.results

        // Another player or filter
        function onModelReset() {
            Qt.callLater(list.positionViewAtBeginning);
        }
    }

    Component {
        id: hints

        ColumnLayout {
            spacing: 6

            QuickFilters {
                id: quick

                Layout.fillWidth: true
                oneLine: root.stacked || root.cramped
            }
            Connections {
                target: root

                function onSubmitFilters() {
                    quick.submit();
                }
            }
            FilterSummary {
                Layout.fillWidth: true
                onClicked: root.openFilter()
            }
            AppText {
                Layout.fillWidth: true
                visible: text
                text: PlayerSearch.notice
                color: Theme.warning
                font.pixelSize: Theme.px(13)
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
    }
    Component {
        id: status

        SearchStatus {
            listEmpty: list.count === 0
        }
    }
}
