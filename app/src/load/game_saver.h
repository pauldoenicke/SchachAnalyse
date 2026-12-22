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
    // Returns what went wrong, empty on success.
    Q_INVOKABLE QString save(const QUrl &url) const;
    // Only in the browser: offers the file as a download.
    Q_INVOKABLE void download() const;
    Q_INVOKABLE void copy() const;

private:
    GameSession *session_;
};
