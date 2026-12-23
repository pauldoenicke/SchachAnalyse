// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/game_review.h"
#include "core/notation/pgn_reader.h"
#include "core/notation/uci.h"

#include <QFile>
#include <QString>

#include <cstdlib>
#include <sstream>
#include <vector>

// A historical game with the results of Stockfish 19 for every position at depth 16, so that no test needs the
// engine. The files in games/ hold the PGN and one line per position, from White's point of view:
// cp 37 alt cp 28 pv e2e4 e7e5 … or mate -3 …, and end after the last move.
struct AnalyzedGame
{
    core::Game game;
    std::vector<std::optional<core::Evaluation>> evaluations;
};

inline core::Score readScore(std::istream &text)
{
    std::string kind;
    int value = 0;
    text >> kind >> value;
    if (kind == "mate")
        return core::Mate{std::abs(value), value > 0 ? core::Color::White : core::Color::Black};
    return core::Centipawns{value};
}

inline core::Evaluation readEvaluation(const std::string &line, core::Position position)
{
    std::istringstream text(line);
    core::Evaluation evaluation{readScore(text), {}, std::nullopt};
    std::string word;
    text >> word;
    if (word == "alt") {
        evaluation.alternative = readScore(text);
        text >> word;
    }
    while (text >> word) {
        const std::optional<core::Move> move = core::readUci(position, word);
        if (!move)
            qFatal("Illegal move in test: %s", word.c_str());
        evaluation.line.push_back(*move);
        position = *position.after(*move);
    }
    return evaluation;
}

// name: file in games/ without its ending
inline AnalyzedGame readAnalyzedGame(const QString &name)
{
    QFile file(QStringLiteral(ANALYZED_GAMES "/%1.txt").arg(name));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("Missing game in test: %s", qPrintable(name));
    const QByteArray content = file.readAll();
    const qsizetype separator = content.lastIndexOf("\n\n");
    core::PgnContent pgn = core::readPgn(content.first(separator).toStdString());
    if (pgn.games.size() != 1)
        qFatal("Invalid game in test: %s", qPrintable(name));

    AnalyzedGame result{pgn.games.front(), {}};
    std::istringstream lines(content.sliced(separator + 2).toStdString());
    for (const core::Game::NodeId id : result.game.mainLine()) {
        std::string line;
        std::getline(lines, line);
        const std::optional<core::Evaluation> end = core::evaluationAtEnd(result.game, id);
        result.evaluations.push_back(end ? *end : readEvaluation(line, result.game.node(id).position));
    }
    return result;
}
