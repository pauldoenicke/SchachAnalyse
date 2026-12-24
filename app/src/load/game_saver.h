// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QUrl>

class GameSession;

// Writes the current game with all variations as PGN.
class GameSaver : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit GameSaver(GameSession *session, QObject *parent = nullptr);
    static GameSaver *create(QQmlEngine *engine, QJSEngine *);

    Q_INVOKABLE QString suggestedFileName() const;
    // Address for the dialog in which the user chooses a file
    Q_INVOKABLE QUrl suggestedFile() const;
    // What would be lost if saving replaced the file of the game now. Empty if nothing would
    Q_INVOKABLE QString overwriteProblem() const;
    // Into the file of the game, even if there is such a problem
    Q_INVOKABLE QString overwrite() const { return save(file()); }
    // Returns what went wrong, empty on success.
    Q_INVOKABLE QString save(const QUrl &url) const;
    // Only in the browser: offers the file as a download.
    Q_INVOKABLE void download() const;
    Q_INVOKABLE void copy() const;

private:
    QUrl file() const;

    GameSession *session_;
};
