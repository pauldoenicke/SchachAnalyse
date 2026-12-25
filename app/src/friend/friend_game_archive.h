// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "game/game_file.h"

#include <QObject>
#include <QQmlEngine>

#include <optional>

// Keeps every finished game against a friend as a file of its own, if the user wants that. The app asks once before the
// first room. Only the desktop app has it: phones and browsers offer no way back to such files.
class FriendGameArchive : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ isAvailable CONSTANT FINAL)
    // The user has answered the question.
    Q_PROPERTY(bool decided READ isDecided NOTIFY changed FINAL)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY changed FINAL)
    // Where the files are, as the system writes it
    Q_PROPERTY(QString folder READ folder CONSTANT FINAL)

public:
    explicit FriendGameArchive(QObject *parent = nullptr);

    bool isAvailable() const;
    bool isDecided() const;
    bool isEnabled() const;
    void setEnabled(bool enabled);
    // The app asks again.
    Q_INVOKABLE void reset();
    QString folder() const;

    // Writes the game completely or not at all. If a file already holds everything about it, that one is returned, so
    // no game is there twice. Such a file has the same players, the same headers Date and Time, all of the moves, and
    // the result if there is one. Returns nothing if the game is in no file afterwards.
    std::optional<GameFile> add(const core::Game &game) const;

signals:
    void changed();

private:
    const QString folder_;
};
