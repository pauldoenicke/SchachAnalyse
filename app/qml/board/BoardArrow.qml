// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes

// Arrow over the whole board, given as an outline in units of one square.
Shape {
    id: root

    required property list<point> outline
    required property color color
    required property real squareSize

    preferredRendererType: Shape.CurveRenderer
    opacity: Theme.drawingOpacity

    ShapePath {
        fillColor: root.color
        strokeWidth: -1
        scale: Qt.size(root.squareSize, root.squareSize)

        PathPolyline { path: root.outline }
    }
}
