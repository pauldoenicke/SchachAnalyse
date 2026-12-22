// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/input.h"

#include "sources/input/username.h"

#include <QRegularExpression>

namespace {

bool matches(const QString &text, const QRegularExpression &pattern)
{
    return pattern.match(text).hasMatch();
}

bool looksLikeFen(const QString &text)
{
    // Even if ranks are missing, so that the error message is about the position.
    static const QRegularExpression pattern(QStringLiteral("\\A[1-9pnbrqkPNBRQK]+(/[1-9pnbrqkPNBRQK]+){3,}(\\s|\\z)"));
    return matches(text, pattern);
}

const QString moveNumber = QStringLiteral(
    "[0-9]+\\s*\\.[\\s.]*([KQRBN]?[a-h]?[1-8]?x?[a-h][1-8]|O-O|0-0)");

// Even with links, which headers and comments can contain
bool isCertainlyPgn(const QString &text)
{
    static const QRegularExpression header(QStringLiteral("^\\s*\\[\\s*[A-Za-z0-9_]+\\s+\""),
                                           QRegularExpression::MultilineOption);
    static const QRegularExpression firstMove(QStringLiteral("\\A") + moveNumber);
    return matches(text, header) || matches(text, firstMove);
}

bool looksLikePgn(const QString &text)
{
    static const QRegularExpression numberedMove(QStringLiteral("(\\A|\\s)") + moveNumber);
    static const QRegularExpression plainMoves(
        QStringLiteral("\\A([a-h][34]|N[acfh]3)[!?]*(\\s+([a-h][3-6]|N[acfh]6)\\b|\\z)"));
    // "Nf3" alone is rather a player, but new names have at least three characters, so "e4" is a move.
    return matches(text, numberedMove) || (matches(text, plainMoves) && (text.size() < 3 || !isUsername(text)));
}

// Apps share a link together with a sentence.
QString linkIn(const QString &text)
{
    static const QRegularExpression chessCom(
        QStringLiteral("(?<![\\w./-])(https?://)?([a-z0-9-]+\\.)*chess\\.com([/?#][^\\s<>\"]*)?(?=[\\s<>\"]|\\z)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression any(QStringLiteral("https?://[^\\s<>\"]+|\\A([a-z0-9-]+\\.)+[a-z]{2,}(/\\S*)?\\z"),
                                        QRegularExpression::CaseInsensitiveOption);
    for (const QRegularExpression &pattern : {chessCom, any}) {
        const QRegularExpressionMatch match = pattern.match(text);
        if (match.hasMatch()) {
            static const QRegularExpression punctuation(QStringLiteral("[.,;:!?)]+\\z"));
            return match.captured().remove(punctuation);
        }
    }
    return {};
}

Input inputFromLink(const QString &text)
{
    const std::optional<ChessComLink> link = readChessComLink(text);
    if (!link)
        return {Input::Kind::UnsupportedLink};
    if (link->game)
        return {.kind = Input::Kind::GameLink, .link = *link->game};
    return {.kind = Input::Kind::Username, .username = link->username};
}

} // namespace

Input readInput(const QString &text)
{
    QString trimmed = text;
    trimmed.remove(QChar::ByteOrderMark);
    // Websites use spaces that forbid a line break.
    trimmed.replace(QChar::Nbsp, u' ').replace(QChar(0x202F), u' ');
    trimmed = trimmed.trimmed();
    if (trimmed.isEmpty())
        return {Input::Kind::Empty};
    if (isCertainlyPgn(trimmed))
        return {Input::Kind::Pgn, trimmed};
    if (looksLikeFen(trimmed))
        return {Input::Kind::Fen, trimmed};
    if (const QString link = linkIn(trimmed); !link.isEmpty())
        return inputFromLink(link);
    if (looksLikePgn(trimmed))
        return {Input::Kind::Pgn, trimmed};

    // The number of a game. A name of so many digits can still be entered with "@".
    static const QRegularExpression number(QStringLiteral("\\A[0-9]{8,18}\\z"));
    if (matches(trimmed, number))
        return {.kind = Input::Kind::GameLink, .link = {GameLink::Kind::Live, trimmed}};
    if (trimmed.startsWith(u'@'))
        trimmed.removeFirst();
    if (isUsername(trimmed))
        return {.kind = Input::Kind::Username, .username = trimmed};
    return {Input::Kind::Unknown};
}
