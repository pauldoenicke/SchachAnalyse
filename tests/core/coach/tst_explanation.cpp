// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"
#include "analyzed_game.h"

#include "core/coach/effects.h"
#include "core/coach/explanation.h"

#include <QTest>

using namespace core;

namespace {

const QStringList kGames{"opera", "immortal", "byrne_fischer", "capablanca_tartakower"};

std::size_t plyOf(std::size_t move, Color player)
{
    return 2 * move - (player == Color::White ? 1 : 0);
}

MoveExplanation explain(const AnalyzedGame &analyzed, std::size_t move, Color player)
{
    std::optional<MoveExplanation> explanation = explainMove(analyzed.game, plyOf(move, player), analyzed.evaluations);
    if (!explanation)
        qFatal("No explanation in test");
    return *explanation;
}

// One move from a position, with everything the engine would say. The game counts as finished.
MoveExplanation explainSingle(const char *fen, const char *move, const char *before, const char *after)
{
    const Position start = positionFromFen(fen);
    AnalyzedGame analyzed{Game(start), {}};
    const std::optional<Game::NodeId> id = analyzed.game.play(*readUci(start, move));
    analyzed.game.setResult(Result::Draw);
    analyzed.evaluations.push_back(readEvaluation(before, start));
    const std::optional<Evaluation> end = evaluationAtEnd(analyzed.game, *id);
    analyzed.evaluations.push_back(end ? *end : readEvaluation(after, analyzed.game.node(*id).position));
    return explain(analyzed, 1, start.sideToMove() == Color::White ? Color::White : Color::Black);
}

} // namespace

class TestExplanation : public QObject
{
    Q_OBJECT

private slots:
    void everyMoveHasFewReasons_data();
    void everyMoveHasFewReasons();
    void theory();
    void goodMoves();
    void weakMoves();
    void allowedMate();
    void missedMate();
    void missedWinByStalemate();
    void lossThatWouldHappenAnyway();
    void drawByRepetition();
    void onlyFinishedGames();
    void incompleteAnalysis();
};

void TestExplanation::everyMoveHasFewReasons_data()
{
    QTest::addColumn<QString>("name");
    for (const QString &name : kGames)
        QTest::newRow(qPrintable(name)) << name;
}

void TestExplanation::everyMoveHasFewReasons()
{
    QFETCH(QString, name);
    const AnalyzedGame analyzed = readAnalyzedGame(name);
    for (std::size_t ply = 1; ply < analyzed.game.mainLine().size(); ++ply) {
        const std::optional<MoveExplanation> explanation = explainMove(analyzed.game, ply, analyzed.evaluations);
        QVERIFY(explanation);
        const std::size_t reasons = explanation->reasons.size() + (explanation->punishment ? 1 : 0);
        QVERIFY(reasons >= 1 && reasons <= 2);
        QCOMPARE(explanation->moveClass, reviewMove(analyzed.game, ply, analyzed.evaluations)->moveClass);
        if (isWeak(explanation->moveClass))
            QVERIFY(explanation->better);
        if (explanation->better) {
            QVERIFY(explanation->better->first.move != explanation->played.move);
            QVERIFY(explanation->better->first.position.after(explanation->better->first.move));
        }
        if (explanation->punishment)
            QVERIFY(explanation->better);
    }
}

void TestExplanation::theory()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    const MoveExplanation named = explain(opera, 2, Color::Black);
    QCOMPARE(named.moveClass, MoveClass::Theory);
    QCOMPARE(named.opening->name, "Philidor Defense");
    QCOMPARE(named.reasons.size(), 1);
    QVERIFY(!explain(opera, 3, Color::Black).opening); // theory, but the position has no name of its own
    QVERIFY(!explain(opera, 4, Color::Black).opening); // no longer theory
}

void TestExplanation::goodMoves()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    const MoveExplanation sacrifice = explain(opera, 10, Color::White);
    QCOMPARE(sacrifice.moveClass, MoveClass::Brilliant);
    QCOMPARE(sacrifice.reasons.front().motif, Motif::Sacrifice);
    QCOMPARE(sacrifice.reasons.front().after, Standing::Won);
    QVERIFY(!sacrifice.better && !sacrifice.punishment);

    const MoveExplanation great = explain(opera, 7, Color::White);
    QCOMPARE(great.moveClass, MoveClass::Great);
    QCOMPARE(great.reasons.front().motif, Motif::OnlyGoodMove);
    QCOMPARE(great.reasons.front().before, Standing::Better);
    QCOMPARE(great.reasons.front().after, Standing::Won);

    QCOMPARE(explain(opera, 16, Color::Black).reasons.front().motif, Motif::OnlyLegalMove);
    const MoveExplanation mate = explain(opera, 17, Color::White);
    QCOMPARE(mate.reasons.size(), 1);
    QCOMPARE(mate.reasons.front().motif, Motif::Checkmate);
}

void TestExplanation::weakMoves()
{
    const AnalyzedGame immortal = readAnalyzedGame("immortal");
    const MoveExplanation losesRook = explain(immortal, 18, Color::White); // 18. Bd6
    QVERIFY(losesRook.punishment);
    QCOMPARE(losesRook.punishment->reason.motif, Motif::CapturedLoosePiece);
    QCOMPARE(writeUci(losesRook.punishment->first.move), "b2a1");
    QCOMPARE(losesRook.punishment->reason.material.amount, MaterialGain::Amount::Rook);
    QCOMPARE(writeUci(losesRook.better->first.move), "a1e1");

    const MoveExplanation slow = explain(immortal, 7, Color::Black); // 7... Nh5
    QCOMPARE(slow.reasons.back().motif, Motif::LostTime);
    QCOMPARE(slow.better->reason.motif, Motif::Development);

    const MoveExplanation opened = explain(readAnalyzedGame("opera"), 10, Color::Black); // 10... cxb5
    QCOMPARE(opened.reasons.back().motif, Motif::WeakenedKing);
}

void TestExplanation::allowedMate()
{
    const MoveExplanation allowed = explain(readAnalyzedGame("immortal"), 20, Color::Black); // 20... Na6
    QVERIFY(allowed.punishment);
    QCOMPARE(allowed.punishment->reason.motif, Motif::ForcedMate);
    QCOMPARE(allowed.punishment->reason.number, 2); // after the first move of the mate in 3
    // The class is good because everything loses. The mate still has to be mentioned.
    const MoveExplanation lost = explain(readAnalyzedGame("opera"), 15, Color::Black);
    QCOMPARE(lost.moveClass, MoveClass::Good);
    QVERIFY(lost.punishment);
    QCOMPARE(lost.punishment->reason.motif, Motif::ForcedMate);
    QVERIFY(lost.better);
    // Nothing could be done any more, so nobody is blamed.
    QVERIFY(!explain(readAnalyzedGame("byrne_fischer"), 38, Color::White).punishment);
}

void TestExplanation::missedMate()
{
    constexpr const char *kFen = "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1";
    const MoveExplanation missed = explainSingle(kFen, "g2g3", "mate 1 alt cp 560 pv d1d8", "cp 550 pv g7g6");
    QVERIFY(missed.better);
    QCOMPARE(missed.better->reason.motif, Motif::BackRankMate);
    // A long mate in a won position is no reason to criticize a good move.
    const MoveExplanation longer = explainSingle(kFen, "g2g3", "mate 9 alt cp 1500 pv d1d7", "cp 1500 pv g7g6");
    QCOMPARE(longer.moveClass, MoveClass::Excellent);
    QVERIFY(!longer.better);
    // The next search no longer finds the mate after the engine's own move. That is nobody's mistake.
    QVERIFY(!explainSingle(kFen, "g2g3", "mate 3 alt cp 1500 pv g2g3", "cp 1500 pv g7g6").better);
    QVERIFY(!explainSingle(kFen, "g2g3", "cp 0 alt cp -100 pv g2g3", "mate -3 pv g7g6").better);
}

void TestExplanation::missedWinByStalemate()
{
    const MoveExplanation stalemate =
        explainSingle("7k/8/6K1/8/8/8/8/5Q2 w - - 0 1", "f1f7", "mate 1 alt mate 2 pv f1f8", "");
    QCOMPARE(stalemate.moveClass, MoveClass::Blunder);
    QCOMPARE(stalemate.reasons.front().motif, Motif::Stalemate);
    QVERIFY(stalemate.better);
    QCOMPARE(stalemate.better->reason.motif, Motif::Checkmate);
}

void TestExplanation::lossThatWouldHappenAnyway()
{
    // White loses a rook in any case, so that does not explain why this move is worse.
    const MoveExplanation explanation =
        explainSingle("4k3/8/8/8/8/2b5/8/R3K1R1 w - - 0 1", "e1f1", "cp 150 alt cp 100 pv e1e2 c3a1 g1a1 e8d7",
                      "cp -100 pv c3a1 g1g8 e8f7 g8g1");
    QVERIFY(isWeak(explanation.moveClass));
    QVERIFY(explanation.punishment); // Here the bishop is not taken back.
    const MoveExplanation same =
        explainSingle("4k3/8/8/8/8/2b5/8/R3K1R1 w - - 0 1", "e1f1", "cp 150 alt cp 100 pv e1e2 c3a1 g1g8 e8f7",
                      "cp -100 pv c3a1 g1g8 e8f7 g8g1");
    QVERIFY(!same.punishment);
}

void TestExplanation::drawByRepetition()
{
    AnalyzedGame analyzed{Game(), {}};
    analyzed.evaluations.push_back(Evaluation{Centipawns{0}, {}, std::nullopt});
    for (const char *move : {"g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1", "f6g8"}) {
        const Position &position = analyzed.game.node(analyzed.game.mainLine().back()).position;
        analyzed.game.play(*readUci(position, move));
        analyzed.evaluations.back()->line = {*readUci(position, move)};
        analyzed.evaluations.push_back(Evaluation{Centipawns{0}, {}, std::nullopt});
    }
    analyzed.game.setResult(Result::Draw);
    const auto has = [&](std::size_t ply) {
        const std::vector<Reason> reasons = explainMove(analyzed.game, ply, analyzed.evaluations)->reasons;
        return std::ranges::count(reasons, Motif::RepeatedPosition, &Reason::motif) > 0;
    };
    QVERIFY(has(8));
    QVERIFY(!has(4)); // only the second time
}

void TestExplanation::onlyFinishedGames()
{
    AnalyzedGame opera = readAnalyzedGame("opera");
    AnalyzedGame open{Game(), opera.evaluations};
    for (std::size_t ply = 1; ply < 20; ++ply)
        open.game.play(*opera.game.node(opera.game.mainLine()[ply]).move);
    QVERIFY(!explainMove(open.game, 10, open.evaluations));
    open.game.setResult(Result::WhiteWins);
    QVERIFY(explainMove(open.game, 10, open.evaluations));
}

void TestExplanation::incompleteAnalysis()
{
    AnalyzedGame opera = readAnalyzedGame("opera");
    QVERIFY(!explainMove(opera.game, 0, opera.evaluations));
    QVERIFY(!explainMove(opera.game, opera.game.mainLine().size(), opera.evaluations));
    opera.evaluations[10].reset();
    QVERIFY(!explainMove(opera.game, 10, opera.evaluations));
    QVERIFY(!explainMove(opera.game, 11, opera.evaluations));
    QVERIFY(explainMove(opera.game, 9, opera.evaluations));
    // An engine that names no move
    opera = readAnalyzedGame("opera");
    opera.evaluations[17]->line.clear();
    QVERIFY(!explainMove(opera.game, 18, opera.evaluations));
}

QTEST_GUILESS_MAIN(TestExplanation)
#include "tst_explanation.moc"
