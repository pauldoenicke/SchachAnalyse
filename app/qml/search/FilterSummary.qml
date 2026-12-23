// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Active filters that the quick filters do not show. Leads to the sheet that does.
AppButton {
    id: control

    visible: PlayerSearch.hiddenFilters.length > 0
    text: PlayerSearch.hiddenFilters.join("\u00a0· ")
    Accessible.name: qsTr("Filter ändern: %1").arg(text)

    contentItem: AppText {
        text: control.text
        font.pixelSize: Theme.px(14)
        font.weight: Font.DemiBold
        verticalAlignment: Text.AlignVCenter
    }
}
