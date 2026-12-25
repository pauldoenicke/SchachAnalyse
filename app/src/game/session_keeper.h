// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/session_store.h"

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

#include <optional>

class GameSession;

// Phones close apps in the background whenever they need the memory. So the games, the place in them and the view are
// stored soon after every change and come back at every start. Windows of the desktop and pages of the browser are
// closed on purpose, there this does nothing.
//
// A running game against a friend is not part of it, SeatStore takes care of that one.
class SessionKeeper : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // What restore() has brought back. The view is empty if there was nothing.
    Q_PROPERTY(QString restoredView READ restoredView CONSTANT FINAL)
    Q_PROPERTY(bool restoredFlipped READ isRestoredFlipped CONSTANT FINAL)

public:
    // session has to live longer than this object.
    explicit SessionKeeper(GameSession *session, QObject *parent = nullptr);
    static SessionKeeper *create(QQmlEngine *engine, QJSEngine *);

    // Call it once, before the window exists and after a game against a friend is back, which has set the lock then.
    // Afterwards, everything is stored.
    void restore();

    QString restoredView() const { return view_; }
    bool isRestoredFlipped() const { return flipped_; }

    // What the window shows now
    Q_INVOKABLE void remember(const QString &view, bool flipped);
    // Stores everything at once. Returns false if something could get lost, for example because the disk is full.
    Q_INVOKABLE bool store();

private:
    void storeSoon();
    void storeEnd();

    GameSession *const session_;
    std::optional<SessionStore> store_; // Empty unless restore() was called.
    QString view_;
    bool flipped_ = false;
    QString shownView_;
    bool shownFlipped_ = false;
    QByteArray stored_; // what the file contains
    QTimer soon_;
    QTimer started_;
};
