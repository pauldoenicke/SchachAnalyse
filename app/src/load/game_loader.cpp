// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_loader.h"

#include "game/game_session.h"
#include "load/problem_text.h"
#include "load/source_error_text.h"
#include "load/text_encoding.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>

#include <utility>

GameLoader::GameLoader(GameSession *session, QObject *parent) : QObject(parent), session_(session)
{
    waitTimer_.setInterval(1000);
    connect(&waitTimer_, &QTimer::timeout, this, &GameLoader::waitTextChanged);
    connect(session, &GameSession::gameChanged, this, [this] {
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
        if (session_->isReplacementPending() && !handsOver_)
            cancel();
    });
    connect(session, &GameSession::replacementCancelled, this, [this] { next_ = {}; });
}

GameLoader::~GameLoader()
{
    // The source reports the end of its requests while the other members are already gone.
    if (source_)
        source_->disconnect(this);
}

GameLoader *GameLoader::create(QQmlEngine *engine, QJSEngine *)
{
    return new GameLoader(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"));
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
    return fromNetwork_ && source_->state() == GameSource::State::Loading;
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

void GameLoader::loadText(const QString &text)
{
    const Input::Kind kind = readInput(text).kind;
    fromNetwork_ = kind == Input::Kind::GameLink; // A search shows its own progress.
    link_ = kind == Input::Kind::GameLink ? text : QString();
    usernameGiven_ = false;
    nextUsername_.clear();
    open(text);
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
    // Phones and browsers use addresses of their own, which QFile understands as they are.
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!file.open(QIODevice::ReadOnly)) {
        fail(tr("Die Datei lässt sich nicht öffnen. Prüfe, ob sie noch da ist und du sie lesen darfst."));
        return;
    }
    // One byte more than allowed, so that the reader notices.
    const QByteArray bytes = file.read(core::kMaxPgnBytes + 1);
    if (bytes.trimmed().isEmpty()) {
        fail(tr("Die Datei ist leer. Wähle eine andere PGN-Datei."));
        return;
    }
    const QString text = decodeText(bytes);
    // Opening a file must not send anything to the internet.
    const Input::Kind kind = readInput(text).kind;
    if (kind == Input::Kind::Pgn || kind == Input::Kind::Fen)
        loadText(text);
    else
        fail(tr("In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei."));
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
    if (row < 0 || row >= source_->search()->rowCount())
        return;
    fromNetwork_ = true;
    rowOpened_ = true;
    usernameGiven_ = false;
    usernameWasWrong_ = false;
    setMessages({}, notice_);
    source_->openSearchResult(row);
    emit stateChanged();
}

void GameLoader::submitUsername(const QString &username)
{
    if (!isUsernameNeeded())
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
    usernameWasWrong_ = false;
    nextUsername_.clear();
    source_->cancel();
    emit stateChanged();
}

void GameLoader::choose(int row)
{
    show(choices_.game(row), {.notice = notice_});
}

void GameLoader::dismissChoices()
{
    choices_.setGames({});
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

    if (result.games.size() > 1) {
        std::vector<core::Game> games;
        games.reserve(static_cast<std::size_t>(result.games.size()));
        for (const LoadedGame &loaded : result.games)
            games.push_back(loaded.game);
        setMessages({}, notice);
        choices_.setGames(std::move(games));
        emit inputNeeded();
        return;
    }
    const LoadedGame &loaded = result.games.constFirst();
    NextGame next{.notice = notice, .fromSearch = rowOpened_};
    // Without a name from the user, a linked game does not tell which of the players is meant.
    if (loaded.summary && (rowOpened_ || usernameGiven_))
        next.bottomSide = loaded.summary->color == GameSummary::Black ? BlackSide : WhiteSide;
    show(loaded.game, std::move(next));
}

void GameLoader::useError(const SourceError &error)
{
    using enum SourceError::Code;
    const bool isWrongName = error.code == PlayerNotFound || error.code == AccountClosed || error.code == GameNotFound
        || error.code == GameNotAmongRecent;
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

void GameLoader::show(core::Game game, NextGame next)
{
    next_ = std::move(next);
    handsOver_ = true;
    session_->setGame(std::move(game));
    handsOver_ = false;
}

void GameLoader::fail(const QString &error)
{
    setMessages(error, {});
    emit inputNeeded();
}

void GameLoader::setMessages(const QString &error, const QString &notice)
{
    error_ = error;
    notice_ = notice;
    emit messagesChanged();
}
