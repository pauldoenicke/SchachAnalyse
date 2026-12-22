// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

// Background behind the board: a gradient with an optional motif.
Rectangle {
    id: root

    required property themeSurfaces surfaces
    property string motif

    gradient: Gradient {
        GradientStop { position: 0; color: root.surfaces.window }
        GradientStop { position: 1; color: root.surfaces.windowEnd }
    }

    Image {
        // Steps, so that resizing the window does not draw a new picture for every pixel.
        readonly property int step: 64

        anchors.centerIn: parent
        width: Math.ceil(root.width / step) * step
        height: Math.ceil(root.height / step) * step
        visible: root.motif && root.width > 0
        source: visible ? "image://tinted/" + root.surfaces.motif.toString().slice(1) + "/backdrops/" + root.motif + ".svg" : ""
        sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
    }
}
