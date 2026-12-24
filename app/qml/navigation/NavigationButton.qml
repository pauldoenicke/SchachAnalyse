// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Opens one view. The arrangement of icon and text depends on the bar.
AbstractButton {
    id: control

    property bool current: false
    // Text below the icon instead of beside it
    property bool vertical: false
    property bool iconOnly: false

    implicitHeight: Math.max(Theme.touchSize, contentItem.implicitHeight + 8)
    font.pixelSize: vertical ? Math.min(Theme.px(13), 22) : Theme.px(16)
    font.weight: Font.DemiBold
    opacity: enabled ? 1 : 0.45
    Accessible.role: Accessible.PageTab
    Accessible.selected: current
    ToolTip.visible: iconOnly && hovered
    ToolTip.delay: 600
    ToolTip.text: text

    contentItem: Item {
        implicitHeight: control.vertical ? symbol.height + 2 + label.implicitHeight : Math.max(symbol.height, label.implicitHeight)

        Icon {
            id: symbol

            x: control.vertical || control.iconOnly ? (parent.width - width) / 2 : 14
            y: control.vertical ? 0 : (parent.height - height) / 2
            icon: control.icon.source
        }
        AppText {
            id: label

            visible: !control.iconOnly
            x: control.vertical ? 0 : symbol.x + symbol.width + 12
            y: control.vertical ? symbol.y + symbol.height + 2 : (parent.height - height) / 2
            width: parent.width - x
            text: control.text
            font: control.font
            horizontalAlignment: control.vertical ? Text.AlignHCenter : Text.AlignLeft
            // At the bottom, a second line would take height from the board.
            wrapMode: control.vertical ? Text.NoWrap : Text.WordWrap
            // At the bottom, long words in wide fonts would not fit beside each other.
            fontSizeMode: control.vertical ? Text.HorizontalFit : Text.FixedSize
            minimumPixelSize: 11
        }
    }
    background: Rectangle {
        radius: Theme.radius
        color: control.current || control.hovered ? Theme.raised : "transparent"

        FocusRing { target: control }
    }
}
