// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

Button {
    id: control

    // The most important button of a view
    property bool primary: false
    // With a line around it, for a surface of the same color
    property bool outlined: false
    // Shrinks its text instead of wrapping it
    property bool singleLine: false
    property color ink: primary ? Theme.accentInk : Theme.ink

    implicitHeight: Math.max(Theme.touchSize, implicitContentHeight + 16)
    horizontalPadding: 14
    opacity: enabled ? 1 : 0.45
    font.pixelSize: Theme.px(16)
    font.weight: Font.DemiBold

    contentItem: AppText {
        text: control.text
        font: control.font
        color: control.ink
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: control.singleLine ? Text.NoWrap : Text.Wrap
        fontSizeMode: control.singleLine ? Text.HorizontalFit : Text.FixedSize
        minimumPixelSize: 11
    }
    background: Rectangle {
        radius: Theme.radius
        color: control.primary ? Theme.accent : control.hovered || control.down ? Theme.hovered : Theme.raised
        border.color: control.primary && (control.hovered || control.down) ? Theme.accentInk
            : control.outlined && !control.primary ? Theme.accentLine : "transparent"
        border.width: 2

        FocusRing { target: control }
    }
}
