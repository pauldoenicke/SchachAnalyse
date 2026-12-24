// SPDX-License-Identifier: GPL-3.0-or-later
#include "analyzed_game.h"

#include "core/coach/game_summary.h"

#include <QTest>

using namespace core;
using Kind = GameSummary::KeyMoment::Kind;

namespace {

// Moves 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 with these scores for White, best moves without interest
AnalyzedGame gameWithScores(const std::vector<int> &scores, Result result)
{
    AnalyzedGame analyzed{Game(), {}};
    for (const char *move : {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6"})
        analyzed.game.play(*readUci(analyzed.game.node(analyzed.game.mainLine().back()).position, move));
    analyzed.game.setResult(result);
    for (std::size_t index = 0; index < scores.size(); ++index) {
        const Position &position = analyzed.game.node(analyzed.game.mainLine()[index]).position;
        analyzed.evaluations.push_back(
            Evaluation{Centipawns{scores[index]}, {position.legalMoves().front()}, Centipawns{scores[index]}});
    }
    return analyzed;
}

} // namespace

class TestGameSummary : public QObject
{
    Q_OBJECT

private slots:
    void historicalGames();
    void keyMoment();
    void drawWithMissedWin();
    void onlyFinishedAndComplete();
};

void TestGameSummary::historicalGames()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    const GameSummary summary = *summarize(opera.game, opera.evaluations);
    QCOMPARE(summary.keyMoment->kind, Kind::Mistake);
    QCOMPARE(summary.keyMoment->ply, 18); // 9... b5
    QCOMPARE(summary.keyMoment->winner, Color::White);
    QCOMPARE(summary.white.moves, 17);
    QCOMPARE(summary.white.weakMoves, 0);
    QCOMPARE(summary.black.moves, 16);
    QCOMPARE(summary.black.weakMoves, 4);
    // One sacrifice, one double threat, one lost queen: nothing happened twice.
    QVERIFY(!summary.black.problem);

    // Black won nearly everything. His opponent's sacrifices are no lost material.
    const AnalyzedGame immortal = readAnalyzedGame("immortal");
    QVERIFY(summarize(immortal.game, immortal.evaluations)->black.problem != GameSummary::Problem::LostMaterial);

    const AnalyzedGame capablanca = readAnalyzedGame("capablanca_tartakower");
    const GameSummary endgame = *summarize(capablanca.game, capablanca.evaluations);
    QCOMPARE(endgame.keyMoment->ply, 66); // 33... Nf5
}

void TestGameSummary::keyMoment()
{
    const auto momentOf = [](const std::vector<int> &scores, Result result) {
        const AnalyzedGame analyzed = gameWithScores(scores, result);
        return summarize(analyzed.game, analyzed.evaluations)->keyMoment;
    };
    // The last change counts, not the first one.
    const auto late = momentOf({0, 0, 500, 0, 0, 0, 600}, Result::WhiteWins);
    QCOMPARE(late->ply, 6);
    QCOMPARE(late->kind, Kind::Mistake);
    // The score creeps over the limit with a move of the winner.
    const auto slow = momentOf({0, 0, 290, 310, 320, 330, 340}, Result::WhiteWins);
    QCOMPARE(slow->ply, 3);
    QCOMPARE(slow->kind, Kind::Turn);
    // Won on time or by resignation in an even position: nobody can name a moment.
    QVERIFY(!momentOf({0, 0, 0, 0, 0, 0, 0}, Result::WhiteWins));
    QVERIFY(!momentOf({0, 0, 0, 0, 0, 0, 500}, Result::BlackWins));
}

void TestGameSummary::drawWithMissedWin()
{
    const AnalyzedGame missed = gameWithScores({0, 0, 0, 400, 450, 0, 0}, Result::Draw);
    const auto moment = summarize(missed.game, missed.evaluations)->keyMoment;
    QCOMPARE(moment->kind, Kind::MissedWin);
    QCOMPARE(moment->ply, 5);
    QCOMPARE(moment->winner, Color::White);
    // The last chance decides, even if an earlier one was greater.
    const AnalyzedGame twice = gameWithScores({900, 0, 0, 400, 400, 0, 0}, Result::Draw);
    const auto last = summarize(twice.game, twice.evaluations)->keyMoment;
    QCOMPARE(last->kind, Kind::MissedWin);
    QCOMPARE(last->ply, 5);
    const AnalyzedGame even = gameWithScores({0, 30, 0, 30, 0, 30, 0}, Result::Draw);
    QVERIFY(!summarize(even.game, even.evaluations)->keyMoment);
}

void TestGameSummary::onlyFinishedAndComplete()
{
    AnalyzedGame analyzed = gameWithScores({0, 0, 0, 0, 0, 0, 0}, Result::Open);
    QVERIFY(!summarize(analyzed.game, analyzed.evaluations));
    analyzed.game.setResult(Result::Draw);
    QVERIFY(summarize(analyzed.game, analyzed.evaluations));
    analyzed.evaluations[3].reset();
    QVERIFY(!summarize(analyzed.game, analyzed.evaluations));
}

QTEST_GUILESS_MAIN(TestGameSummary)
#include "tst_game_summary.moc"
