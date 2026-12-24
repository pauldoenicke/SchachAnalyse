// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// A move that shows its position on the small board before it is played: with the mouse on it, with the keyboard
// focus, or while a finger rests on it. A finger that then moves on chooses among all moves in view.
AbstractButton {
    id: control

    property movePath path
    // Empty space around it that belongs to the button for a finger
    property real fingerMargin: 0
    readonly property bool previewed: MovePreview.source === control
    // The finger is choosing. Lifting it does not play anything.
    property bool held: false
    // Pressed for long, but with the mouse, or there is nothing to preview. That is still a click.
    property bool slow: false

    function endHold() {
        if (held)
            MovePreview.close();
        held = false;
        slow = false;
    }

    onVisualFocusChanged: visualFocus ? MovePreview.show(control) : MovePreview.leave(control)
    onPathChanged: MovePreview.refresh(control)
    onPressAndHold: {
        held = MovePreview.touched && path.node >= 0;
        slow = !held;
        if (held)
            MovePreview.hold(control);
    }
    onReleased: {
        const clicks = slow;
        endHold();
        if (clicks)
            clicked();
    }
    onCanceled: endHold()

    // Not the property of the button, which is switched off on some systems
    HoverHandler {
        onHoveredChanged: hovered ? MovePreview.point(control) : MovePreview.leave(control)
    }
    PointHandler {
        acceptedDevices: PointerDevice.TouchScreen
        onPointChanged: if (control.held) MovePreview.drag(control, point.position.x, point.position.y)
    }
}
