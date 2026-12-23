// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../../core/coach/analyzed_game.h"

#include "analysis/engine_result.h"

#include <QTemporaryFile>

// Answers for the mode "scripted" of tests/engine/test_engine.cpp, so that the window shows a real analysis at once.
class EngineScript
{
public:
    EngineScript()
    {
        if (!file_.open())
            qFatal("No temporary file");
    }

    // The results for every position of the game
    void add(const AnalyzedGame &analyzed)
    {
        for (std::size_t ply = 0; ply < analyzed.evaluations.size(); ++ply)
            add(analyzed.game, analyzed.game.mainLine()[ply], *analyzed.evaluations[ply]);
        finish();
    }

    // One position of the main line. score from the point of view of White, moves in UCI notation
    void add(const core::Game &game, std::size_t ply, int score, const char *moves)
    {
        const core::Game::NodeId id = game.mainLine()[ply];
        add(game, id, readEvaluation("cp " + std::to_string(score) + " pv " + moves, game.node(id).position));
        finish();
    }

    QStringList arguments() const { return {QStringLiteral("scripted"), file_.fileName()}; }

private:
    void add(const core::Game &game, core::Game::NodeId id, const core::Evaluation &evaluation)
    {
        if (evaluation.line.empty())
            return;
        const Position position = enginePosition(game, id);
        const core::Color side = game.node(id).position.sideToMove();
        QStringList moves;
        for (const core::Move &move : evaluation.line)
            moves << QString::fromStdString(core::writeUci(move));
        const QStringList fields{
            position.moves.isEmpty() ? position.fen : position.fen + QStringLiteral(" moves ") + position.moves.join(u' '),
            scoreFor(side, evaluation.score), moves.join(u' '),
            evaluation.alternative ? scoreFor(side, *evaluation.alternative) : QString()};
        file_.write(fields.join(u'\t').toUtf8() + '\n');
    }
    void finish() { file_.flush(); }

    // Engines answer from the point of view of the side to move.
    static QString scoreFor(core::Color side, const core::Score &score)
    {
        if (const core::Mate *mate = std::get_if<core::Mate>(&score))
            return QStringLiteral("mate %1").arg(mate->winner == side ? mate->moves : -mate->moves);
        const int value = std::get<core::Centipawns>(score).value;
        return QStringLiteral("cp %1").arg(side == core::Color::White ? value : -value);
    }

    QTemporaryFile file_;
};
