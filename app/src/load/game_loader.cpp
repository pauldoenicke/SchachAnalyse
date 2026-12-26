// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_loader.h"

#include "analysis/game_analysis.h"
#include "friend/friend_game.h"
#include "game/game_session.h"
#include "load/file_content.h"
#include "load/problem_text.h"
#include "load/received_file_name.h"
#include "load/save_obstacle.h"
#include "load/source_error_text.h"
#include "load/text_encoding.h"

#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeDatabase>

#include <utility>

GameLoader::GameLoader(GameSession *session, const GameAnalysis *analysis, FriendGame *friendGame, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis), friendGame_(friendGame)
{
    waitTimer_.setInterval(1000);
    connect(&waitTimer_, &QTimer::timeout, this, &GameLoader::waitTextChanged);
    connect(session, &GameSession::gameChanged, this, [this] {
        if (session_->isSwitching())
            return; // The next game still waits.
        // What is still being fetched must not replace the game that the user has chosen in the meantime.
        cancel();
        choices_.setGames({});
        const NextGame shown = std::exchange(next_, {});
        fromSearch_ = shown.fromSearch;
        setMessages({}, shown.notice);
        emit gameShown(shown.bottomSide);
    });
    connect(session, &GameSession::replacementPendingChanged, this, [this] {
        // The user is asked about another game, so none from here may take its place.
        if (session_->isReplacementPending() && !handsOver_) {
            cancel();
            next_ = {};
        }
    });
    connect(session, &GameSession::replacementCancelled, this, [this] { next_ = {}; });
    connect(analysis, &GameAnalysis::lockedChanged, this, &GameLoader::useLock);
}

GameLoader::~GameLoader()
{
    // The source reports the end of its requests while the other members are already gone.
    if (source_)
        source_->disconnect(this);
}

GameLoader *GameLoader::create(QQmlEngine *engine, QJSEngine *)
{
    return new GameLoader(engine->singletonInstance<GameSession *>("OwlMate", "GameSession"),
                          engine->singletonInstance<GameAnalysis *>("OwlMate", "GameAnalysis"),
                          engine->singletonInstance<FriendGame *>("OwlMate", "FriendGame"));
}

void GameLoader::start(const GameSourceSettings &settings)
{
    source_ = std::make_unique<GameSource>(settings);
    connect(source_.get(), &GameSource::loaded, this, &GameLoader::useResult);
    connect(source_.get(), &GameSource::failed, this, &GameLoader::useError);
    connect(source_.get(), &GameSource::stateChanged, this, &GameLoader::useState);
    connect(source_.get(), &GameSource::searchStarted, this, &GameLoader::searchStarted);
    connect(source_.get(), &GameSource::waitingUntilChanged, this, [this] {
        if (source_->waitingUntil().isValid())
            waitTimer_.start();
        else
            waitTimer_.stop();
        emit waitTextChanged();
    });
}

bool GameLoader::isBusy() const
{
    return awaited_ != 0 || (fromNetwork_ && source_->state() == GameSource::State::Loading);
}

QString GameLoader::busyText() const
{
    return awaited_ != 0 ? tr("Datei wird gelesen …") : tr("Partie wird gesucht …");
}

bool GameLoader::isUsernameNeeded() const
{
    return usernameWasWrong_ || source_->state() == GameSource::State::WaitingForUsername;
}

QString GameLoader::waitText() const
{
    const QDateTime end = source_->waitingUntil();
    if (!end.isValid())
        return {};
    const qint64 seconds = std::max<qint64>(0, (QDateTime::currentDateTimeUtc().msecsTo(end) + 999) / 1000);
    return tr("Chess.com bittet um eine Pause. Automatisch weiter in %1.")
        .arg(QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar(u'0')));
}

QString GameLoader::describe(const QString &text) const
{
    if (friendGame_->recognizes(text))
        return tr("Erkannt: Nachricht für eine Partie mit einem Freund");
    switch (readInput(text).kind) {
    case Input::Kind::Empty: return tr("Die Art der Eingabe wird automatisch erkannt.");
    case Input::Kind::Username: return tr("Erkannt: Benutzername auf Chess.com");
    case Input::Kind::GameLink: return tr("Erkannt: Partie-Link");
    case Input::Kind::Pgn: return tr("Erkannt: PGN-Partie");
    case Input::Kind::Fen: return tr("Erkannt: FEN-Stellung");
    case Input::Kind::UnsupportedLink: return tr("Dieser Link führt zu keiner Partie auf Chess.com.");
    case Input::Kind::Unknown: break;
    }
    return tr("Nicht erkannt. Gib einen Benutzernamen, einen Partie-Link, PGN oder FEN ein.");
}

bool GameLoader::isSingleLine(const QString &text) const
{
    const Input::Kind kind = readInput(text).kind;
    return kind != Input::Kind::Empty && kind != Input::Kind::Pgn && kind != Input::Kind::Unknown;
}

QString GameLoader::refusal()
{
    return tr("Während einer Partie gegen einen Freund lässt sich keine andere Partie laden. Spiele sie zuerst zu Ende.");
}

bool GameLoader::isLocked() const
{
    // Another window may have begun or ended a game just now.
    friendGame_->refreshLock();
    return analysis_->isLocked();
}

bool GameLoader::refuses()
{
    if (!isLocked())
        return false;
    emit refused(refusal());
    return true;
}

void GameLoader::useLock()
{
    if (!analysis_->isLocked())
        return;
    cancel();
    dismissChoices();
    session_->cancelReplacement();
}

QString GameLoader::dropProblem(const QList<QUrl> &addresses, const QString &text) const
{
    const bool isLocked = this->isLocked();
    if (addresses.isEmpty() && friendGame_->recognizes(text) && friendGame_->state() != FriendGame::Elsewhere)
        return {};
    if (isLocked)
        return refusal();
    if (addresses.size() > 1)
        return tr("Bitte nur eine Datei ablegen");
    const QUrl address = addresses.value(0);
    if (address.isLocalFile()) {
        const QFileInfo file(address.toLocalFile());
        // Not every system knows that a PGN is a text.
        if (file.isFile() && file.suffix().compare(QStringLiteral("pgn"), Qt::CaseInsensitive) == 0)
            return {};
        const QMimeType type = QMimeDatabase().mimeTypeForFile(address.toLocalFile());
        // Loading explains what is wrong with an empty file.
        const bool readable = type.inherits(QStringLiteral("text/plain")) || type.name() == QStringLiteral("application/x-zerosize");
        return readable ? QString() : tr("Diese Datei enthält keine Schachpartie");
    }
    // A link from the browser is an address as well.
    const Input::Kind kind = readInput(address.isEmpty() ? text : address.toString()).kind;
    const bool known = kind != Input::Kind::Empty && kind != Input::Kind::Unknown && kind != Input::Kind::UnsupportedLink;
    return known ? QString() : tr("Hier lassen sich nur PGN, FEN und Partie-Links ablegen");
}

void GameLoader::loadText(const QString &text)
{
    // During a game, the friend may need another invitation to come back.
    if (friendGame_->recognizes(text) && friendGame_->state() != FriendGame::Elsewhere) {
        cancel();
        friendGame_->enter(text);
        return;
    }
    if (refuses())
        return;
    awaited_ = 0;
    const Input::Kind kind = readInput(text).kind;
    fromNetwork_ = kind == Input::Kind::GameLink; // A search shows its own progress.
    replaces_ = false;
    link_ = kind == Input::Kind::GameLink ? text : QString();
    file_ = {};
    usernameGiven_ = false;
    nextUsername_.clear();
    open(text);
}

void GameLoader::loadUnsaved(const QString &pgn)
{
    if (refuses())
        return;
    loadText(pgn);
    file_.isSaved = false;
}

void GameLoader::open(const QString &text)
{
    rowOpened_ = false;
    usernameWasWrong_ = false;
    dismissChoices(); // They would cover what comes now.
    setMessages({}, notice_);
    source_->open(text);
    emit stateChanged();
}

void GameLoader::loadFile(const QUrl &url)
{
    if (refuses())
        return;
    const std::optional<QByteArray> content = readFile(url);
    if (url.isLocalFile())
        useFile({.url = url}, content);
    else // The address says nothing to people, but the system knows the name.
        useFile({.name = receivedFileName(QFileInfo(url.toString()).fileName())}, content);
}

void GameLoader::loadContent(const QString &name, const std::optional<QByteArray> &content)
{
    if (!refuses())
        useFile({.name = receivedFileName(name)}, content);
}

int GameLoader::awaitFile()
{
    if (refuses())
        return 0;
    cancel();
    setMessages({}, {}); // about something else
    awaited_ = ++lastAwaited_;
    emit stateChanged();
    return awaited_;
}

void GameLoader::finishFile(int number, const QString &name, const std::optional<QByteArray> &content)
{
    if (number == 0 || number != awaited_)
        return;
    awaited_ = 0;
    emit stateChanged();
    loadContent(name, content);
}

void GameLoader::useFile(const GameFile &file, const std::optional<QByteArray> &bytes)
{
    awaited_ = 0;
    if (!bytes) {
        fail(tr("Die Datei lässt sich nicht öffnen. Prüfe, ob sie noch da ist und du sie lesen darfst."));
        return;
    }
    if (bytes->trimmed().isEmpty()) {
        fail(tr("Die Datei ist leer. Wähle eine andere PGN-Datei."));
        return;
    }
    const QString text = decodeText(*bytes);
    // Opening a file must not send anything to the internet.
    const Input::Kind kind = readInput(text).kind;
    if (kind == Input::Kind::Pgn || kind == Input::Kind::Fen) {
        loadText(text);
        // The result arrives later. Phones and browsers lend a file only for a moment.
        file_ = {file.url, file.name, file.url.isEmpty() ? QByteArray() : *bytes};
    } else {
        fail(tr("In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei."));
    }
}

void GameLoader::loadClipboard()
{
    const QString text = QGuiApplication::clipboard()->text();
    if (text.trimmed().isEmpty())
        fail(tr("In der Zwischenablage ist kein Text. Kopiere zuerst einen Partie-Link, PGN, FEN oder einen Benutzernamen."));
    else
        loadText(text);
}

void GameLoader::loadExample()
{
    QFile file(QStringLiteral(":/games/opera.pgn"));
    if (file.open(QIODevice::ReadOnly))
        loadText(QString::fromUtf8(file.readAll()));
}

void GameLoader::loadSearchResult(int row)
{
    if (row < 0 || row >= source_->search()->rowCount() || refuses())
        return;
    awaited_ = 0;
    fromNetwork_ = true;
    replaces_ = false;
    file_ = {};
    rowOpened_ = true;
    usernameGiven_ = false;
    usernameWasWrong_ = false;
    setMessages({}, notice_);
    source_->openSearchResult(row);
    emit stateChanged();
}

void GameLoader::submitUsername(const QString &username)
{
    if (!isUsernameNeeded() || refuses())
        return;
    usernameGiven_ = true;
    if (source_->state() == GameSource::State::WaitingForUsername) {
        setMessages({}, notice_);
        source_->openWithUsername(username);
        return;
    }
    // The source has given up after a wrong name, so it first has to ask again.
    nextUsername_ = username;
    open(link_);
}

void GameLoader::cancel()
{
    awaited_ = 0;
    replaces_ = false;
    usernameWasWrong_ = false;
    nextUsername_.clear();
    source_->cancel();
    emit stateChanged();
}

void GameLoader::choose(int row)
{
    if (!refuses())
        show(choices_.game(row), choicesFile_, {.notice = notice_, .isSaved = choicesAreSaved_});
}

void GameLoader::dismissChoices()
{
    choices_.setGames({});
}

void GameLoader::confirmReplacement()
{
    const GameFile file = session_->pendingFile();
    if (file.url.isEmpty()) {
        session_->confirmReplacement();
        return;
    }
    const std::optional<QByteArray> content = readFile(file.url);
    if (content && fingerprintOf(*content) == file.fingerprint) {
        session_->confirmReplacement();
        return;
    }
    session_->cancelReplacement();
    loadFile(file.url);
    // With several unsaved games, the decision was only about one of them.
    replaces_ = source_->state() == GameSource::State::Loading && !session_->coversMoves();
}

void GameLoader::dismissMessages()
{
    setMessages({}, {});
}

void GameLoader::useResult(const LoadResult &result)
{
    QStringList notices;
    if (!result.issues.empty())
        notices << tr("Nicht alles war lesbar.") + u'\n' + pgnProblemsText(result.issues);
    if (result.runningGames > 0)
        notices << tr("Laufende Partien von Chess.com fehlen, bis sie beendet sind: %1").arg(result.runningGames);
    const QString notice = notices.join(u'\n');
    const bool replaces = std::exchange(replaces_, false);
    GameFile file;
    if (!file_.url.isEmpty()) {
        file = {file_.url, fingerprintOf(file_.content), saveObstacle(file_.url.fileName(), file_.content, result)};
        emit fileRead(file.url);
    }
    file.name = file_.name;
    const bool isSaved = file_.isSaved;
    file_ = {};

    if (result.games.size() > 1) {
        std::vector<core::Game> games;
        games.reserve(static_cast<std::size_t>(result.games.size()));
        for (const LoadedGame &loaded : result.games)
            games.push_back(loaded.game);
        // The latest wish counts, and the choice would end together with the question about another game.
        session_->cancelReplacement();
        setMessages({}, notice);
        choicesFile_ = file;
        choicesAreSaved_ = isSaved;
        choices_.setGames(std::move(games));
        emit inputNeeded();
        return;
    }
    const LoadedGame &loaded = result.games.constFirst();
    NextGame next{.notice = notice, .fromSearch = rowOpened_, .isSaved = isSaved};
    // Without a name, a linked game does not tell which of the players is meant.
    const QString named = readInput(link_).link.username;
    if (loaded.summary && (rowOpened_ || usernameGiven_))
        next.bottomSide = loaded.summary->color == GameSummary::Black ? BlackSide : WhiteSide;
    else if (loaded.summary && named.compare(loaded.summary->black.name, Qt::CaseInsensitive) == 0)
        next.bottomSide = BlackSide;
    else if (loaded.summary && named.compare(loaded.summary->white.name, Qt::CaseInsensitive) == 0)
        next.bottomSide = WhiteSide;
    if (loaded.summary)
        emit onlineGameRead(*loaded.summary);
    show(loaded.game, std::move(file), std::move(next));
    if (replaces)
        session_->confirmReplacement();
}

void GameLoader::useError(const SourceError &error)
{
    using enum SourceError::Code;
    const bool isWrongName = error.code == PlayerNotFound || error.code == AccountClosed || error.code == GameNotFound
        || error.code == GameNotAmongRecent;
    replaces_ = false;
    file_ = {};
    usernameWasWrong_ = usernameGiven_ && !link_.isEmpty() && !rowOpened_ && isWrongName;
    emit stateChanged();
    fail(sourceErrorText(error));
}

void GameLoader::useState()
{
    const bool waiting = source_->state() == GameSource::State::WaitingForUsername;
    if (waiting && !nextUsername_.isEmpty()) {
        source_->openWithUsername(std::exchange(nextUsername_, {}));
        return;
    }
    emit stateChanged();
    if (waiting)
        emit inputNeeded();
}

void GameLoader::show(core::Game game, GameFile file, NextGame next)
{
    next_ = std::move(next);
    handsOver_ = true;
    session_->setGame(std::move(game), std::move(file), next_.isSaved);
    handsOver_ = false;
}

void GameLoader::fail(const QString &error)
{
    // The view for loading must not cover a game against a friend.
    if (refuses())
        return;
    setMessages(error, {});
    emit inputNeeded();
}

void GameLoader::setMessages(const QString &error, const QString &notice)
{
    error_ = error;
    notice_ = notice;
    emit messagesChanged();
}
