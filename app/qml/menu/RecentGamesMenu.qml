// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQml.Models

// The games that were opened last. Only where files stay in their place.
AppMenu {
    id: root

    required property Commands commands

    title: qsTr("Zuletzt geöffnet")
    enabled: RecentGames.names.length > 0 && commands.canLoad

    Instantiator {
        model: RecentGames.names
        onObjectAdded: (index, object) => root.insertItem(index, object as AppMenuItem)
        onObjectRemoved: (index, object) => root.removeItem(object as AppMenuItem)

        AppMenuItem {
            id: entry

            required property string modelData
            required property int index

            command: Command {
                // The names come from files, so & is a normal character.
                text: entry.modelData.replace(/&/g, "&&")
                keys: ""
                onTriggered: RecentGames.open(entry.index)
            }
        }
    }
    MenuSeparator {}
    AppMenuItem { command: root.commands.clearRecentGames }
}
