// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/presented_game.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"

#include <QList>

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

bool isInvisible(char32_t character)
{
    const QChar::Category category = QChar::category(character);
    return category == QChar::Other_Control || category == QChar::Other_Format || category == QChar::Other_Surrogate
        || category == QChar::Other_NotAssigned || category == QChar::Other_PrivateUse;
}

// Without invisible characters, and never with half a character at the limit
QString text(const core::Game &game, const char *header)
{
    const std::string_view value = game.header(header);
    QString text;
    for (const char32_t character : QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size())).toUcs4()) {
        if (character == 0xFFFD || isInvisible(character)) // also what was left of a broken encoding
            continue;
        const QString part = QString::fromUcs4(&character, 1);
        if (text.size() + part.size() > kLongestGameInfo)
            break;
        text += part;
    }
    return text;
}

bool isPlainText(const QString &text)
{
    if (text.size() > kLongestGameInfo)
        return false;
    const QList<uint> characters = text.toUcs4();
    // A lone surrogate becomes U+FFFD, which is no character of a name either.
    return std::ranges::none_of(characters, [](uint character) { return character == 0xFFFD || isInvisible(character); });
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
    return {text(game, "White"), text(game, "Black"), QString::fromLatin1(core::toText(game.result())), text(game, "Date")};
}

bool isValid(const PresentationInfo &info)
{
    return isPlainText(info.white) && isPlainText(info.black) && isPlainText(info.date)
        && (info.result == u"1-0" || info.result == u"0-1" || info.result == u"1/2-1/2" || info.result == u"*");
}

} // namespace room
