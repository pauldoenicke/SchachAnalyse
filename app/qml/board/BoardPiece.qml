// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

// Picture of a piece. Can slide in from another square.
Image {
    id: root

    property string code

    function slideFrom(dx: real, dy: real) {
        slide.stop();
        offset.x = dx;
        offset.y = dy;
        slide.start();
    }

    // Ends a slide that no longer fits the position.
    function settle() {
        slide.complete();
    }

    source: code ? Theme.piece(code) : ""
    // The provider draws exactly the pixels of the screen, which keeps the edges sharp.
    sourceSize: Qt.size(Math.round(width * Screen.devicePixelRatio), Math.round(height * Screen.devicePixelRatio))
    transform: Translate { id: offset }

    ParallelAnimation {
        id: slide

        NumberAnimation { target: offset; property: "x"; to: 0; duration: Theme.duration; easing.type: Easing.OutCubic }
        NumberAnimation { target: offset; property: "y"; to: 0; duration: Theme.duration; easing.type: Easing.OutCubic }
    }
}
