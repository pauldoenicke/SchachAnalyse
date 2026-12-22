// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

// Icon from the resources in any color. source is an address such as qrc:/icons/navigation/first.svg.
Image {
    id: root

    property url icon
    property color color: Theme.ink
    property int size: 22

    width: size
    height: size
    source: icon.toString() ? "image://tinted/" + color.toString().slice(1) + icon.toString().replace("qrc:", "") : ""
    // Exactly the pixels of the screen, so that the lines stay sharp.
    sourceSize: Qt.size(size * Screen.devicePixelRatio, size * Screen.devicePixelRatio)
}
