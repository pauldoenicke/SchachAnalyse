// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

Menu {
    id: menu

    padding: 6
    // As wide as the longest entry, which grows with the text size
    implicitWidth: {
        let widest = 240;
        for (let i = 0; i < count; ++i)
            widest = Math.max(widest, itemAt(i).implicitWidth);
        return widest + 2 * padding;
    }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.line
        radius: Theme.radius
    }
}
