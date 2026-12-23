// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

// Symbol of a move class. Shows nothing for moves without a class.
Image {
    property int moveClass: MoveEvaluation.Unrated
    property real size: 20

    visible: moveClass >= 0
    width: size
    height: size
    source: moveClass >= 0 ? "qrc:/icons/classification/" + MoveClasses.files[moveClass] + ".svg" : ""
    // Exactly the pixels of the screen, so that the edges stay sharp.
    sourceSize: Qt.size(Math.round(size * Screen.devicePixelRatio), Math.round(size * Screen.devicePixelRatio))
    Accessible.role: Accessible.Graphic
    Accessible.name: moveClass >= 0 ? MoveClasses.names[moveClass] : ""
}
