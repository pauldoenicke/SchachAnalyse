// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml

// What the fair play checks do, the same for the creator of a room and for whoever joins it.
QtObject {
    readonly property string checks: qsTr("Beide Apps vergleichen während der Partie Züge und Uhren. Sie melden außerdem, ob die Analyse gesperrt ist und wie oft und wie lange die App im Hintergrund war. Mehr erfahren sie nicht. Nach der Partie seht ihr beide denselben Bericht.")
    readonly property string noChecks: qsTr("Die Apps prüfen einander nicht. Analyse und Coach sind während der Partie trotzdem gesperrt.")
}
