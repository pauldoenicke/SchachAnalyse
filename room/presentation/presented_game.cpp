// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/presented_game.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"

#include <algorithm>

namespace room {

namespace {

// The main line with all headers and the result, nothing else
core::Game mainLineOf(const core::Game &game)
{
    core::Game copy(game.node(core::Game::kStart).position);
    for (const core::Game::Header &header : game.headers())
        copy.setHeader(header.name, header.value);
    const std::vector<core::Game::NodeId> &line = game.mainLine();
    for (auto id = std::next(line.begin()); id != line.end(); ++id)
        copy.record(*game.node(*id).move);
    copy.setResult(game.result());
    return copy;
}

QString text(const core::Game &game, const char *header)
{
    const std::string_view value = game.header(header);
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}

bool isPlainText(const QString &text)
{
    return text.size() <= kLongestGameInfo && std::ranges::none_of(text, [](QChar character) {
               return character.category() == QChar::Other_Control || character.category() == QChar::Other_Format;
           });
}

} // namespace

std::optional<QString> writePresentedGame(const core::Game &game)
{
    if (!game.isFinished())
        return std::nullopt;
    const std::string pgn = core::writePgn(mainLineOf(game));
    if (std::ssize(pgn) > kLongestPresentedGame)
        return std::nullopt;
    return QString::fromStdString(pgn);
}

std::optional<core::Game> readPresentedGame(const QString &pgn)
{
    if (pgn.size() > kLongestPresentedGame)
        return std::nullopt;
    const QByteArray bytes = pgn.toUtf8();
    if (bytes.size() > kLongestPresentedGame)
        return std::nullopt;
    core::PgnContent content = core::readPgn(std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    if (content.games.size() != 1 || !content.issues.empty())
        return std::nullopt;
    core::Game game = mainLineOf(content.games.front());
    if (!game.isFinished())
        return std::nullopt;
    return game;
}

PresentationInfo presentationInfo(const core::Game &game)
{
    return {text(game, "White").left(kLongestGameInfo), text(game, "Black").left(kLongestGameInfo),
            QString::fromLatin1(core::toText(game.result())), text(game, "Date").left(kLongestGameInfo)};
}

bool isValid(const PresentationInfo &info)
{
    return isPlainText(info.white) && isPlainText(info.black) && isPlainText(info.date)
        && (info.result == u"1-0" || info.result == u"0-1" || info.result == u"1/2-1/2" || info.result == u"*");
}

} // namespace room
