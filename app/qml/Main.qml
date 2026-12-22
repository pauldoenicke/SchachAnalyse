// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Window {
    // On phones and in the browser the system determines the size.
    readonly property bool desktop: !["android", "ios", "wasm"].includes(Qt.platform.os)

    title: "SchachAnalyse"
    width: 1120
    height: 760
    minimumWidth: desktop ? 480 : 0
    minimumHeight: desktop ? 640 : 0
    visible: true
    // The palette follows the light and dark mode of the system.
    color: palette.window
}
