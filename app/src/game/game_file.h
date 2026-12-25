// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

// The file that a game comes from, or that it was saved to. Empty if there is none on this device.
struct GameFile {
    QUrl url = {};
    // Of its content when this app read or wrote it last
    QByteArray fingerprint = {};
    // Why saving must not replace the file, because something in it would be lost. Empty if nothing would
    QString obstacle = {};
    // Of a file that has no address of its own here, for example one that another app on a phone has handed over
    QString name = {};
};
