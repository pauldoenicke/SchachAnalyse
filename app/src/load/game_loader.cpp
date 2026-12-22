// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_loader.h"

#include "core/notation/pgn_reader.h"
#include "game/game_session.h"
#include "load/problem_text.h"
#include "load/text_encoding.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>

#include <utility>

namespace {

constexpr int kMaxListedProblems = 3;

bool looksLikeFen(const QString &text)
{
    static const QRegularExpression fen(QStringLiteral(R"(^\s*([pnbrqkPNBRQK1-8]+/){7}[pnbrqkPNBRQK1-8]+(\s|$))"));
    return fen.match(text).hasMatch();
}

bool looksLikePgn(const QString &text)
{
    static const QRegularExpression pgn(QStringLiteral(R"(^\s*[\[({;%]|\d\s*\.|^\s*([a-h][1-8]|[NBRQK][a-h1-8x]|O-O))"));
    return pgn.match(text).hasMatch();
}

QString listed(const std::vector<core::PgnIssue> &issues)
{
    QStringList lines;
    for (const core::PgnIssue &issue : issues) {
        if (lines.size() == kMaxListedProblems) {
            lines << GameLoader::tr("Weitere Hinweise: %1").arg(issues.size() - kMaxListedProblems);
            break;
        }
        lines << pgnProblemText(issue);
    }
    return lines.join(u'\n');
}

} // namespace

GameLoader::GameLoader(GameSession *session, QObject *parent) : QObject(parent), session_(session)
{
    connect(session, &GameSession::gameChanged, this, [this] {
        choices_.setGames({});
        setMessages({}, std::exchange(noticeForNextGame_, {}));
    });
    connect(session, &GameSession::replacementCancelled, this, [this] { noticeForNextGame_.clear(); });
}

GameLoader *GameLoader::create(QQmlEngine *engine, QJSEngine *)
{
    return new GameLoader(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"));
}

QString GameLoader::describe(const QString &text) const
{
    if (text.trimmed().isEmpty())
        return tr("Die Art der Eingabe wird automatisch erkannt.");
    if (looksLikeFen(text))
        return tr("Erkannt: FEN-Stellung");
    if (looksLikePgn(text))
        return tr("Erkannt: PGN-Partie");
    return tr("Nicht erkannt. Füge eine Partie als PGN oder eine Stellung als FEN ein.");
}

void GameLoader::loadText(const QString &text)
{
    if (text.trimmed().isEmpty())
        fail(tr("Hier ist noch nichts zum Laden. Füge eine Partie als PGN oder eine Stellung als FEN ein."));
    else if (looksLikeFen(text))
        loadFen(text);
    else if (looksLikePgn(text))
        loadPgn(text);
    else
        fail(tr("Das ist weder PGN noch FEN. Eine PGN beginnt meist mit „[Event“ oder „1. e4“."));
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
    if (bytes.trimmed().isEmpty())
        fail(tr("Die Datei ist leer. Wähle eine andere PGN-Datei."));
    else
        loadText(decodeText(bytes));
}

void GameLoader::loadClipboard()
{
    const QString text = QGuiApplication::clipboard()->text();
    if (text.trimmed().isEmpty())
        fail(tr("In der Zwischenablage ist kein Text. Kopiere zuerst eine PGN oder FEN oder füge sie in das Textfeld ein."));
    else
        loadText(text);
}

void GameLoader::loadExample()
{
    QFile file(QStringLiteral(":/games/opera.pgn"));
    if (file.open(QIODevice::ReadOnly))
        loadText(QString::fromUtf8(file.readAll()));
}

void GameLoader::choose(int row)
{
    show(choices_.game(row), notice_);
}

void GameLoader::dismissChoices()
{
    choices_.setGames({});
}

void GameLoader::dismissMessages()
{
    setMessages({}, {});
}

void GameLoader::loadFen(const QString &text)
{
    const core::FenResult result = core::readFen(text.trimmed().toStdString());
    if (!result.position) {
        fail(tr("Diese Stellung geht nicht. %1").arg(fenProblemText(result.error)));
        return;
    }
    show(core::Game(*result.position), {});
}

void GameLoader::loadPgn(const QString &text)
{
    core::PgnContent content = core::readPgn(text.toStdString());
    if (content.games.empty()) {
        fail(content.issues.empty() ? tr("Darin steht keine Partie. Wähle einen anderen Text oder eine andere Datei.")
                                    : listed(content.issues) + u'\n' + tr("Berichtige die Stelle im Text oder wähle eine andere Partie."));
        return;
    }
    const QString notice = content.issues.empty() ? QString() : tr("Nicht alles war lesbar.") + u'\n' + listed(content.issues);
    if (content.games.size() > 1) {
        setMessages({}, notice);
        choices_.setGames(std::move(content.games));
        emit inputNeeded();
        return;
    }
    show(std::move(content.games.front()), notice);
}

void GameLoader::show(core::Game game, const QString &notice)
{
    noticeForNextGame_ = notice;
    session_->setGame(std::move(game));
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
