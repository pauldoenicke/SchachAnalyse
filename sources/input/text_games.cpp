// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/text_games.h"

#include <utility>

namespace {

LoadResult failure(SourceError error)
{
    return {.error = std::move(error)};
}

bool isFromChessCom(const core::Game &game)
{
    for (const char *name : {"Site", "Link", "Source"}) {
        const std::string_view value = game.header(name);
        if (QString::fromUtf8(value.data(), qsizetype(value.size())).contains(u"chess.com", Qt::CaseInsensitive))
            return true;
    }
    return false;
}

} // namespace

LoadResult readPgnText(const QString &text)
{
    core::PgnContent content = core::readPgn(text.toStdString());
    LoadResult result;
    for (core::Game &game : content.games) {
        if (isFromChessCom(game) && !game.isFinished())
            ++result.runningGames;
        else
            result.games.append({std::move(game)});
    }
    result.issues = std::move(content.issues);
    if (!result.games.isEmpty())
        return result;
    if (result.runningGames > 0) {
        result.error = SourceError{SourceError::Code::GameNotFinished};
        return result;
    }
    SourceError error{SourceError::Code::InvalidPgn};
    error.pgnIssues = result.issues;
    result.error = std::move(error);
    return result;
}

LoadResult readFenText(const QString &text)
{
    const core::FenResult fen = core::readFen(text.toStdString());
    if (!fen.position) {
        SourceError error{SourceError::Code::InvalidFen};
        error.fenError = fen.error;
        return failure(std::move(error));
    }
    return {.games = {LoadedGame{core::Game(*fen.position)}}};
}

LoadResult readArchivedGame(const ArchivedGame &archived)
{
    const GameSummary &summary = archived.summary;
    if (!summary.isStandardChess())
        return failure({SourceError::Code::UnsupportedVariant, summary.variant});
    core::PgnContent content = core::readPgn(std::string_view(archived.pgn.constData(), std::size_t(archived.pgn.size())));
    if (content.games.size() != 1) {
        SourceError error{SourceError::Code::InvalidPgn};
        error.pgnIssues = std::move(content.issues);
        return failure(std::move(error));
    }
    // The archive only contains games that have ended, but aborted ones look like open ones.
    if (!content.games.front().isFinished() && summary.outcome != GameSummary::Aborted)
        return failure({SourceError::Code::GameNotFinished});
    return {.games = {LoadedGame{std::move(content.games.front()), summary}}, .issues = std::move(content.issues)};
}
