// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Popup over the whole window, dimming included. It has to stay inside of space, which leaves out the camera, the bars of
// the system and the keyboard on the screen.
Popup {
    id: root

    // The window keeps its own contents out of these areas with its padding. The menu bar is no such area.
    readonly property ApplicationWindow app: parent ? parent.ApplicationWindow.window : null
    readonly property Item content: app ? app.contentItem : null
    readonly property real coveredTop: app ? app.SafeArea.margins.top : 0
    readonly property real coveredBottom: content ? app.height - content.y - content.height : 0
    readonly property rect space: content ? Qt.rect(content.x, coveredTop, content.width, app.height - coveredTop - coveredBottom)
                                          : Qt.rect(0, 0, 0, 0)

    parent: Overlay.overlay
    x: space.x + (space.width - width) / 2
    y: space.y + (space.height - height) / 2
    modal: true
    focus: true
}
