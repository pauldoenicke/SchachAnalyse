// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/uci_parser.h"

#include "engine/position_check.h"

#include <algorithm>
#include <utility>

namespace {

// Far above anything Stockfish reports (20000 at most).
constexpr int maximumScore = 1'000'000;

// Value after a keyword. Empty if it is missing or not a suitable number.
template<typename Number>
std::optional<Number> numberAfter(const QStringList &words, const QString &key)
{
    const qsizetype at = words.indexOf(key);
    if (at < 0 || at + 1 >= words.size())
        return std::nullopt;
    bool ok = false;
    const qlonglong value = words.at(at + 1).toLongLong(&ok);
    if (!ok || !std::in_range<Number>(value))
        return std::nullopt;
    return Number(value);
}

QStringList wordsOf(const QString &line)
{
    return line.split(u' ', Qt::SkipEmptyParts);
}

} // namespace

EngineIdentity UciParser::identity(const QString &text)
{
    const QString trimmed = text.trimmed();
    return {trimmed.section(u' ', 0, 0), trimmed.section(u' ', 1)};
}

void UciParser::readOption(const QString &line, EngineLimits &limits)
{
    const QStringList words = wordsOf(line);
    if (words.size() < 3 || words.at(0) != u"option" || words.at(1) != u"name")
        return;
    OptionRange *range = words.at(2) == u"Threads" ? &limits.threads
        : words.at(2) == u"Hash"                   ? &limits.hashMb
        : words.at(2) == u"MultiPV"                ? &limits.multiPv
                                                   : nullptr;
    const auto minimum = numberAfter<int>(words, QStringLiteral("min"));
    const auto maximum = numberAfter<int>(words, QStringLiteral("max"));
    if (range && minimum && maximum && *minimum <= *maximum)
        *range = {*minimum, *maximum};
}

std::optional<SearchLine> UciParser::searchLine(const QString &line)
{
    QStringList words = wordsOf(line);
    // Free text follows after "string".
    if (words.size() < 2 || words.at(0) != u"info" || words.at(1) == u"string")
        return std::nullopt;

    SearchLine result;
    if (const qsizetype pv = words.indexOf(QStringLiteral("pv")); pv >= 0) {
        result.moves = words.mid(pv + 1);
        words.resize(pv);
        if (result.moves.isEmpty() || !std::ranges::all_of(result.moves, isUciMove))
            return std::nullopt;
    }

    const auto depth = numberAfter<int>(words, QStringLiteral("depth"));
    const auto centipawns = numberAfter<int>(words, QStringLiteral("cp"));
    const auto mate = numberAfter<int>(words, QStringLiteral("mate"));
    if (!depth || *depth < 0 || (!centipawns && !mate))
        return std::nullopt;
    const int score = mate ? *mate : *centipawns;
    if (score < -maximumScore || score > maximumScore)
        return std::nullopt;
    // The variation is only missing if there is no legal move, Stockfish then reports depth 0.
    if (result.moves.isEmpty() && *depth != 0)
        return std::nullopt;

    result.depth = *depth;
    result.selectiveDepth = numberAfter<int>(words, QStringLiteral("seldepth")).value_or(0);
    result.index = numberAfter<int>(words, QStringLiteral("multipv")).value_or(1);
    result.isMate = mate.has_value();
    result.score = score;
    result.isBound = words.contains(u"lowerbound") || words.contains(u"upperbound");
    result.nodes = numberAfter<quint64>(words, QStringLiteral("nodes")).value_or(0);
    result.nodesPerSecond = numberAfter<quint64>(words, QStringLiteral("nps")).value_or(0);
    return result;
}

std::optional<QString> UciParser::bestMove(const QString &line)
{
    const QStringList words = wordsOf(line);
    if (words.size() < 2 || words.at(0) != u"bestmove")
        return std::nullopt;
    if (words.at(1) == u"(none)")
        return QString();
    return isUciMove(words.at(1)) ? std::optional(words.at(1)) : std::nullopt;
}
