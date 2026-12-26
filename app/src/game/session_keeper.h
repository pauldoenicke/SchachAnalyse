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
    // Something could not be restored. As long as there are files that were put aside, and the user has not dismissed
    // the message about them, it comes back at every start.
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged FINAL)
    // Whether the games in question can be found at all
    Q_PROPERTY(bool canOpenLost READ canOpenLost NOTIFY noticeChanged FINAL)
    // All files that were put aside, also after the message about them was dismissed
    Q_PROPERTY(QStringList filesAside READ filesAside NOTIFY noticeChanged FINAL)

public:
    // session has to live longer than this object.
    explicit SessionKeeper(GameSession *session, QObject *parent = nullptr);
    static SessionKeeper *create(QQmlEngine *engine, QJSEngine *);

    // Call it once, before the window exists and after a game against a friend is back, which has set the lock then.
    // Afterwards, everything is stored.
    void restore();

    QString restoredView() const { return view_; }
    bool isRestoredFlipped() const { return flipped_; }

    QString notice() const;
    bool canOpenLost() const { return !lostGames_.isEmpty() && !hasLosses_; }
    // As PGN, for the loader
    Q_INVOKABLE QString lostGames() const { return lostGames_.join(QStringLiteral("\n\n")); }
    // The files stay aside in any case. If not even that was possible, the message only stays away until the next start.
    Q_INVOKABLE void dismissNotice();

    QStringList filesAside() const { return filesAside_; }
    // Every game of these files that the loader can show, as PGN. Empty if there is none.
    Q_INVOKABLE QString gamesIn(const QStringList &files) const;
    // Whether each of them can be read now. If not, nobody knows what is in them.
    Q_INVOKABLE bool canRead(const QStringList &files) const;
    // For good. Returns false if some are still there.
    Q_INVOKABLE bool deleteAside(const QStringList &files);

    // What the window shows now
    Q_INVOKABLE void remember(const QString &view, bool flipped);
    // Stores everything at once. Returns false if something could get lost, for example because the disk is full.
    Q_INVOKABLE bool store();

signals:
    void noticeChanged();

private:
    // False as long as the file has something that nothing else has.
    bool makeRoom();
    // Which files are aside, and which of them the user does not know about yet
    void lookAside();
    void storeSoon();
    void storeEnd();

    GameSession *const session_;
    std::optional<SessionStore> store_; // Empty unless restore() was called.
    QString view_;
    bool flipped_ = false;
    bool hasLosses_ = false; // The file in its place is not completely restored.
    bool isDismissed_ = false; // until the next start
    bool hasUnknownFiles_ = false;
    bool hasUnreadFiles_ = false; // of the unknown ones, because they could not be read
    QStringList filesAside_;
    QStringList lostGames_; // of the ones that the user does not know about yet
    QString shownView_;
    bool shownFlipped_ = false;
    QByteArray stored_; // what the file contains
    QTimer soon_;
    QTimer started_;
};
