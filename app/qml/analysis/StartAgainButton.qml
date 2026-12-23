// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Replaces results that come from another level or engine than the chosen one. Until then they stay.
AppButton {
    required property Commands commands

    visible: GameAnalysis.outdated
    primary: true
    action: commands.analyze
}
