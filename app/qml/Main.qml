// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Window {
    // Auf dem Handy und im Browser bestimmt das System die Größe.
    readonly property bool desktop: !["android", "ios", "wasm"].includes(Qt.platform.os)

    title: "SchachAnalyse"
    width: 1120
    height: 760
    minimumWidth: desktop ? 480 : 0
    minimumHeight: desktop ? 640 : 0
    visible: true
    // Die Palette folgt Hell und Dunkel des Systems.
    color: palette.window
}
