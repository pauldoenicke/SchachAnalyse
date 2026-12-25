// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Scrolling view with a title. On narrow windows it covers the board and has a way back.
Item {
    id: root

    property string title
    property bool canGoBack: false
    property string backText: qsTr("Zurück zum Brett")
    default property alias content: column.content
    readonly property alias contentHeight: column.contentHeight

    signal back

    function showTop() {
        column.contentY = 0;
    }

    ScrollColumn {
        id: column

        anchors.fill: parent
        horizontalMargin: 16
        verticalMargin: 14

        RowLayout {
            spacing: 4

            IconButton {
                visible: root.canGoBack
                text: root.backText
                icon.source: "qrc:/icons/navigation/previous.svg"
                onClicked: root.back()
            }
            AppText {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: Theme.px(18)
                font.weight: Font.ExtraBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
        }
    }
}
