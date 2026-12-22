// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One of several options that need no preview.
AppButton {
    id: control

    property bool chosen: false

    primary: chosen
    icon.source: chosen ? "qrc:/icons/controls/check.svg" : ""
    Accessible.role: Accessible.RadioButton
    Accessible.checked: chosen
}
