// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Title of one part of a page
AppText {
    Layout.fillWidth: true
    Layout.topMargin: 8
    font.weight: Font.Bold
    Accessible.role: Accessible.Heading
    Accessible.name: text
}
