// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "load/game_choice_model.h"

#include <QObject>
#include <QQmlEngine>
#include <QUrl>

class GameSession;

// Reads PGN or FEN from text, files and the clipboard and hands the game to the GameSession.
class GameLoader : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Why nothing could be loaded
    Q_PROPERTY(QString error READ error NOTIFY messagesChanged FINAL)
    // What is missing although a game was loaded
    Q_PROPERTY(QString notice READ notice NOTIFY messagesChanged FINAL)
    // Filled if the text contains several games. choose() picks one.
    Q_PROPERTY(GameChoiceModel *choices READ choices CONSTANT FINAL)

public:
    explicit GameLoader(GameSession *session, QObject *parent = nullptr);
    static GameLoader *create(QQmlEngine *engine, QJSEngine *);

    QString error() const { return error_; }
    QString notice() const { return notice_; }
    GameChoiceModel *choices() { return &choices_; }

    // Describes what the text seems to be, for display while typing.
    Q_INVOKABLE QString describe(const QString &text) const;
    Q_INVOKABLE void loadText(const QString &text);
    Q_INVOKABLE void loadFile(const QUrl &url);
    Q_INVOKABLE void loadClipboard();
    Q_INVOKABLE void loadExample();
    Q_INVOKABLE void choose(int row);
    Q_INVOKABLE void dismissChoices();
    Q_INVOKABLE void dismissMessages();

signals:
    void messagesChanged();
    // error or choices need the attention of the user.
    void inputNeeded();

private:
    void loadFen(const QString &text);
    void loadPgn(const QString &text);
    void show(core::Game game, const QString &notice);
    void fail(const QString &error);
    void setMessages(const QString &error, const QString &notice);

    GameSession *session_;
    GameChoiceModel choices_;
    QString error_;
    QString notice_;
    QString noticeForNextGame_; // The session may still ask the user before it shows the game.
};
