// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/position_check.h"

#include <QRegularExpression>

#include <algorithm>

namespace {

// anchoredPattern instead of ^ and $, because $ would accept a trailing line break.
QRegularExpression wholeText(const QString &pattern)
{
    return QRegularExpression(QRegularExpression::anchoredPattern(pattern));
}

bool hasEightFiles(const QString &rank)
{
    int files = 0;
    for (const QChar c : rank)
        files += c.isDigit() ? c.digitValue() : 1;
    return files == 8;
}

} // namespace

std::optional<QString> positionProblem(const Position &position)
{
    static const QRegularExpression fen = wholeText(
        QStringLiteral("([1-8pnbrqkPNBRQK]{1,8}(?:/[1-8pnbrqkPNBRQK]{1,8}){7})"
                       " [wb] (?:-|(?=[KQkq])K?Q?k?q?) (?:-|[a-h][36]) [0-9]{1,3} [0-9]{1,4}"));

    const QRegularExpressionMatch match = fen.match(position.fen);
    if (!match.hasMatch())
        return QStringLiteral("Malformed FEN");
    const QStringList ranks = match.captured(1).split(u'/');
    if (!std::ranges::all_of(ranks, hasEightFiles))
        return QStringLiteral("Malformed FEN: a rank does not have eight files");
    for (const QString &move : position.moves) {
        if (!isUciMove(move))
            return QStringLiteral("Malformed move");
    }
    return std::nullopt;
}

bool isUciMove(const QString &move)
{
    static const QRegularExpression pattern =
        wholeText(QStringLiteral("[a-h][1-8][a-h][1-8][nbrq]?"));
    return pattern.match(move).hasMatch();
}
