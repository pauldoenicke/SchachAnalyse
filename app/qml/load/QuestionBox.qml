// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Question with one button per answer. The first one is the safest and gets the focus.
WindowPopup {
    id: root

    property string title
    property string text
    property list<string> answers
    // Escape and the back button of Android
    property int cancelIndex: answers.length - 1

    signal answered(index: int)

    // The answer that changes nothing
    function cancel() {
        answered(cancelIndex);
    }

    width: Math.min(Theme.px(420), space.width - 24)
    height: Math.min(implicitHeight, space.height - 24)
    padding: 20
    closePolicy: Popup.NoAutoClose
    onAboutToShow: pause.restart()
    onOpened: buttons.itemAt(0).forceActiveFocus(Qt.TabFocusReason)

    // The second tap of a double tap would answer a question that nobody has read yet.
    Timer {
        id: pause

        interval: Application.styleHints.mouseDoubleClickInterval
    }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.line
        radius: 12
    }

    contentItem: Flickable {
        implicitHeight: column.implicitHeight
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: contentHeight > height
        Keys.onEscapePressed: root.cancel()
        Keys.onBackPressed: root.cancel()

        ColumnLayout {
            id: column

            width: parent.width
            spacing: 10

            AppText {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: Theme.px(18)
                font.weight: Font.ExtraBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            AppText {
                Layout.fillWidth: true
                Layout.bottomMargin: 6
                text: root.text
                color: Theme.dim
            }
            Repeater {
                id: buttons

                model: root.answers

                AppButton {
                    required property int index
                    required property string modelData

                    Layout.fillWidth: true
                    primary: index === 0
                    text: modelData
                    onClicked: root.answered(index)
                    // A key that is still held from before the question is no answer.
                    Keys.onPressed: event => event.accepted = event.isAutoRepeat && ![Qt.Key_Tab, Qt.Key_Backtab].includes(event.key)
                }
            }
        }
        // Takes every tap and click until then.
        MouseArea {
            objectName: "answerGuard"
            anchors.fill: column
            visible: pause.running
        }
    }
}
