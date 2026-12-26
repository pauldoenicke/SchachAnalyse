// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/game_file.h"
#include "load/game_choice_model.h"
#include "sources/game_source.h"

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QUrl>

#include <memory>
#include <optional>

class FriendGame;
class GameAnalysis;
class GameSession;

// The one place where games get into the app: passes text, files, the clipboard and results of the
// search to the GameSource and hands the loaded game to the GameSession. During a game against a friend, in this
// or another window of the app, it loads nothing. Invitations and answers of friends go to FriendGame.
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
    // Fetches a game from Chess.com or waits for the content of a file. cancel() stops that.
    Q_PROPERTY(bool busy READ isBusy NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString busyText READ busyText NOTIFY stateChanged FINAL)
    // Chess.com does not tell who played the linked game. submitUsername() continues, cancel() gives up.
    Q_PROPERTY(bool usernameNeeded READ isUsernameNeeded NOTIFY stateChanged FINAL)
    // Set while Chess.com asks the app to wait, also during a search
    Q_PROPERTY(QString waitText READ waitText NOTIFY waitTextChanged FINAL)
    // The game on the board was picked from the results of the search.
    Q_PROPERTY(bool fromSearch READ isFromSearch NOTIFY gameShown FINAL)

public:
    // Who sits at the lower side of the board. Unknown if the game does not tell whose side the user is on.
    enum BottomSide { UnknownSide, WhiteSide, BlackSide };
    Q_ENUM(BottomSide)

    GameLoader(GameSession *session, const GameAnalysis *analysis, FriendGame *friendGame, QObject *parent = nullptr);
    ~GameLoader() override;
    static GameLoader *create(QQmlEngine *engine, QJSEngine *);

    // Call it once before anything else.
    void start(const GameSourceSettings &settings);
    GameSource *source() { return source_.get(); }

    QString error() const { return error_; }
    QString notice() const { return notice_; }
    GameChoiceModel *choices() { return &choices_; }
    bool isBusy() const;
    QString busyText() const;
    bool isUsernameNeeded() const;
    QString waitText() const;
    bool isFromSearch() const { return fromSearch_; }

    // Shows an error instead of a game.
    void fail(const QString &error);

    // For a file that the system hands over without an address on this device, only with a name. Nothing instead of the
    // content means that it could not be read.
    void loadContent(const QString &name, const std::optional<QByteArray> &content);
    // The same if reading takes time, for example because another app only downloads the file now. awaitFile() returns
    // a number for finishFile(), or 0 if nothing can be loaded. Whatever else is loaded meanwhile replaces the file.
    int awaitFile();
    void finishFile(int number, const QString &name, const std::optional<QByteArray> &content);

    // Describes what the text seems to be, for display while typing.
    Q_INVOKABLE QString describe(const QString &text) const;
    // PGN has several lines, everything else is complete at the first line break.
    Q_INVOKABLE bool isSingleLine(const QString &text) const;
    // Why this cannot be dropped on the window. Empty if it may contain a game
    Q_INVOKABLE QString dropProblem(const QList<QUrl> &addresses, const QString &text) const;
    Q_INVOKABLE void loadText(const QString &text);
    // For games that are in no file of the user. Each one counts as unsaved until it is saved.
    Q_INVOKABLE void loadUnsaved(const QString &pgn);
    Q_INVOKABLE void loadFile(const QUrl &url);
    Q_INVOKABLE void loadClipboard();
    Q_INVOKABLE void loadExample();
    Q_INVOKABLE void loadSearchResult(int row);
    Q_INVOKABLE void submitUsername(const QString &username);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void choose(int row);
    Q_INVOKABLE void dismissChoices();
    // Shows the game that waits for the decision about unsaved moves. If its file has changed since, for example
    // because the moves were just saved into it, the file is read again.
    Q_INVOKABLE void confirmReplacement();
    Q_INVOKABLE void dismissMessages();

signals:
    void messagesChanged();
    void stateChanged();
    void waitTextChanged();
    // error, choices or usernameNeeded need the attention of the user.
    void inputNeeded();
    // The text was a username. PlayerSearch has the results.
    void searchStarted();
    void gameShown(GameLoader::BottomSide bottomSide);
    // Something readable was opened, even if the user still has to choose or to decide about unsaved moves.
    void fileRead(const QUrl &file);
    void onlineGameRead(const GameSummary &game);
    // Nothing was loaded because of a game against a friend.
    void refused(const QString &reason);

private:
    // Belongs to a game that the session may still ask about before it shows it.
    struct NextGame {
        QString notice;
        BottomSide bottomSide = UnknownSide;
        bool fromSearch = false;
        bool isSaved = true;
    };

    static QString refusal();
    bool isLocked() const;
    // Tells the user about it.
    bool refuses();
    void useLock();

    void open(const QString &text);
    void useFile(const GameFile &file, const std::optional<QByteArray> &content);
    void useResult(const LoadResult &result);
    void useError(const SourceError &error);
    void useState();
    void show(core::Game game, GameFile file, NextGame next);
    void setMessages(const QString &error, const QString &notice);

    GameSession *session_;
    const GameAnalysis *analysis_; // is locked while any window plays against a friend
    FriendGame *friendGame_;
    std::unique_ptr<GameSource> source_;
    GameChoiceModel choices_;
    GameFile choicesFile_;
    bool choicesAreSaved_ = true;
    QTimer waitTimer_; // counts down the seconds in waitText
    QString error_;
    QString notice_;
    NextGame next_;
    bool fromSearch_ = false;
    bool handsOver_ = false; // The session is just getting a game from here.

    // About the current call of the source
    bool fromNetwork_ = false;
    bool rowOpened_ = false;
    bool usernameGiven_ = false;
    // The file that is being read, and its content if it is on this device
    struct {
        QUrl url;
        QString name;
        QByteArray content;
        bool isSaved = true; // or can at least be loaded again
    } file_;
    int awaited_ = 0; // number of the file that has not arrived yet
    int lastAwaited_ = 0;
    bool replaces_ = false; // The user has already decided about unsaved moves. Only counts for the result that comes next.
    QString link_; // text with the last link, to try again with another name
    QString nextUsername_; // for the moment when the source asks for it
    bool usernameWasWrong_ = false;
};
