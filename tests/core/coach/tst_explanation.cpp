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
    const std::optional<MoveExplanation> explanation = explainMove(analyzed.game, 1, analyzed.evaluations);
    if (!explanation)
        qFatal("No explanation in test");
    return *explanation;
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
    void weakMovesAreExplained();
    void nextStep();
    void preventedCapture();
    void damageAfterBothMoves();
    void sameCaptureIsNoReason();
    void compensationIsNoGain();
    void allowedMate();
    void allowedMateThatComesAnyway();
    void missedMate();
    void slowerMate();
    void visibleGainBeforeLongMate();
    void missedWinByStalemate();
    void lastPieceTakenWithStalemate();
    void pawnIsNotTheWholeStory();
    void sameThreatAtOnce();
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
        QVERIFY(reasons <= (explanation->moveClass == MoveClass::Great ? 3 : 2));
        // Only the opening may stand alone.
        QVERIFY(reasons >= 1 || explanation->moveClass == MoveClass::Theory);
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
    QCOMPARE(named.reasons.front().motif, Motif::Protection);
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
    QCOMPARE(losesRook.punishment->reason.material, gainOf(PieceType::Rook));
    QCOMPARE(writeUci(losesRook.better->first.move), "a1e1");

    // 7... Nh5 allows an attack on this knight two moves later.
    const MoveExplanation attacked = explain(immortal, 7, Color::Black);
    QCOMPARE(attacked.punishment->reason.motif, Motif::LaterThreat);
    QCOMPARE(writeUci(attacked.punishment->reason.move->move), "g2g4");
    QCOMPARE(attacked.better->reason.motif, Motif::PreparesCastling);

    // 14... Ng8 undevelops.
    const MoveExplanation slow = explain(immortal, 14, Color::Black);
    QCOMPARE(slow.punishment->reason.motif, Motif::MoreDevelopment);
    QCOMPARE(slow.punishment->reason.number, 4);

    // 10... cxb5 loses the queen for a rook and a bishop, five half-moves later.
    const MoveExplanation later = explain(readAnalyzedGame("opera"), 10, Color::Black);
    QCOMPARE(later.punishment->reason.motif, Motif::LaterGain);
    QCOMPARE(writeUci(later.punishment->first.move), "c4b5");
    QCOMPARE(writeUci(later.punishment->reason.move->move), "b5d7");
    QCOMPARE(later.punishment->reason.material, (MaterialGain{.worth = 2, .pawns = 1, .bishops = -1, .rooks = -1, .queens = 1}));

    // 33... Nf5 leads to a passed pawn.
    const MoveExplanation passed = explain(readAnalyzedGame("capablanca_tartakower"), 33, Color::Black);
    QCOMPARE(passed.punishment->reason.motif, Motif::LaterPassedPawn);
    QCOMPARE(writeUci(passed.punishment->reason.move->move), "g6f5");
}

// The better move is always there, and with it either a reason or an honest word about the standing.
void TestExplanation::weakMovesAreExplained()
{
    int weak = 0;
    int unexplained = 0;
    for (const QString &name : kGames) {
        const AnalyzedGame analyzed = readAnalyzedGame(name);
        for (std::size_t ply = 1; ply < analyzed.game.mainLine().size(); ++ply) {
            const MoveExplanation explanation = *explainMove(analyzed.game, ply, analyzed.evaluations);
            if (!isWeak(explanation.moveClass))
                continue;
            ++weak;
            QVERIFY(explanation.better);
            const bool vague = std::ranges::count(explanation.reasons, Motif::WorseStanding, &Reason::motif) > 0;
            unexplained += vague && explanation.better->reason.motif >= Motif::Plan ? 1 : 0;
        }
    }
    QVERIFY(weak >= 20);
    QVERIFY2(unexplained <= 1, qPrintable(QStringLiteral("%1 of %2").arg(unexplained).arg(weak)));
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

void TestExplanation::allowedMateThatComesAnyway()
{
    // The better move only lasts one move longer.
    QVERIFY(!explainSingle("8/8/8/8/8/2k5/1r6/3K4 w - - 0 1", "d1e1", "mate -5 alt mate -4 pv d1c1", "mate -4 pv c3d3 e1f1").punishment);
    // Mate in 20 instead of a lost score: a deeper search would find it after both moves.
    const MoveExplanation deep = explainSingle("8/8/8/8/8/2k5/1r6/3K4 w - - 0 1", "d1e1", "cp -1500 alt cp -1600 pv d1c1",
                                               "mate -20 pv c3d3 e1f1");
    QVERIFY(!deep.punishment && !deep.better);
    // Much faster, although everything is lost
    const MoveExplanation faster = explainSingle("8/8/8/8/8/2k5/1r6/3K4 w - - 0 1", "d1e1", "mate -8 alt mate -4 pv d1c1",
                                                 "mate -4 pv c3d3 e1f1");
    QVERIFY(faster.punishment);
    QCOMPARE(faster.punishment->reason.motif, Motif::ForcedMate);
    // Nobody has averted a mate that comes with the next move.
    const MoveExplanation mated = explainSingle("8/8/2pK4/2P4P/4p3/1Q2P1Q1/8/5k2 b - - 0 81", "f1e2", "mate 2 pv f1e2 g3g1 e2f3 b3d1",
                                                "mate 2 pv g3g1 e2f3 b3d1");
    QVERIFY(std::ranges::count(mated.reasons, Motif::AvertedMate, &Reason::motif) == 0);
}

void TestExplanation::missedMate()
{
    constexpr const char *kFen = "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1";
    const MoveExplanation missed = explainSingle(kFen, "g2g3", "mate 1 alt cp 560 pv d1d8", "cp 550 pv g7g6");
    QVERIFY(missed.better);
    QCOMPARE(missed.better->reason.motif, Motif::BackRankMate);
    // The win is still there, but whoever overlooks mate in one wants to know.
    const MoveExplanation slower = explainSingle(kFen, "g2g3", "mate 1 alt mate 3 pv d1d8", "mate 2 pv g7g6 d1d8 g8g7");
    QVERIFY(slower.better);
    QCOMPARE(slower.better->reason.motif, Motif::BackRankMate);
    // A long mate in a won position is no reason to criticize a good move.
    const MoveExplanation longer = explainSingle(kFen, "g2g3", "mate 9 alt cp 1500 pv d1d7", "cp 1500 pv g7g6");
    QCOMPARE(longer.moveClass, MoveClass::Excellent);
    QVERIFY(!longer.better);
    // The next search no longer finds the mate after the engine's own move. That is nobody's mistake.
    QVERIFY(!explainSingle(kFen, "g2g3", "mate 3 alt cp 1500 pv g2g3", "cp 1500 pv g7g6").better);
    QVERIFY(!explainSingle(kFen, "g2g3", "cp 0 alt cp -100 pv g2g3", "mate -3 pv g7g6").better);
}

void TestExplanation::slowerMate()
{
    constexpr const char *kFen = "7k/8/5K2/8/8/8/8/Q7 w - - 0 1";
    // One move longer than before, so two moves lost
    const MoveExplanation slower = explainSingle(kFen, "a1b1", "mate 2 alt mate 3 pv a1g1 h8h7 g1g7", "mate 3 pv h8g8 b1b8 g8h7");
    QVERIFY(slower.better);
    QCOMPARE(slower.better->reason.motif, Motif::ForcedMate);
    // The mate comes as fast as it can.
    QVERIFY(!explainSingle(kFen, "a1b1", "mate 3 alt mate 3 pv a1g1 h8h7 g1g7", "mate 2 pv h8g8 b1b8").better);
}

void TestExplanation::visibleGainBeforeLongMate()
{
    // The queen falls. That it is also mate in eleven explains nothing.
    const MoveExplanation gain = explainSingle("6k1/5ppp/8/3q4/8/2N5/5PPP/6K1 w - - 0 1", "c3d5", "mate 12 alt cp 900 pv c3d5",
                                               "mate 11 pv g7g6 d5f6 g8g7");
    QCOMPARE(gain.reasons.front().motif, Motif::CapturedLoosePiece);
    QVERIFY(std::ranges::count(gain.reasons, Motif::ForcedMate, &Reason::motif) == 0);
    // The same for the player who leaves it hanging.
    const MoveExplanation loss = explainSingle("6k1/5ppp/8/3q4/8/2N5/5PPP/6K1 b - - 0 1", "g7g6", "cp -900 alt cp -800 pv d5d2 h2h3",
                                               "mate 12 pv c3d5 g8g7 g2g3");
    QCOMPARE(loss.punishment->reason.motif, Motif::CapturedLoosePiece);
}

// Quiet moves say how it goes on, and what for.
void TestExplanation::nextStep()
{
    const AnalyzedGame capablanca = readAnalyzedGame("capablanca_tartakower");
    int quiet = 0;
    for (std::size_t ply = 1; ply < capablanca.game.mainLine().size(); ++ply) {
        const MoveExplanation explanation = *explainMove(capablanca.game, ply, capablanca.evaluations);
        if (!explanation.next)
            continue;
        ++quiet;
        QVERIFY(!explanation.better && !explanation.punishment && explanation.reasons.size() == 1);
        const Position after = *explanation.played.position.after(explanation.played.move);
        const bool isLost = standingOf(capablanca.evaluations[ply]->score, explanation.played.position.sideToMove()) == Standing::Lost;
        QCOMPARE(!explanation.next->reply, isLost); // Then the opponent makes the next step.
        const Position before = isLost ? after : *after.after(explanation.next->reply->move);
        QVERIFY(before.repeats(explanation.next->move.first.position));
        QVERIFY(before.after(explanation.next->move.first.move));
        QVERIFY(explanation.next->move.reason.motif < Motif::Plan);
        QCOMPARE(explanation.next->move.reason.player, before.sideToMove());
    }
    QVERIFY(quiet >= 5);
    // A move with a reason of its own needs none.
    QVERIFY(!explain(readAnalyzedGame("opera"), 9, Color::White).next);
}

void TestExplanation::preventedCapture()
{
    // White leaves the rook to the bishop. After the better move it is protected.
    const MoveExplanation explanation =
        explainSingle("4k3/8/8/8/8/2b5/6PP/R5K1 w - - 0 1", "h2h3", "cp 150 alt cp -300 pv a1f1 e8e7 g2g3 e7e6",
                      "cp -300 pv c3a1 g1f2 e8e7 f2e3");
    QCOMPARE(explanation.punishment->reason.motif, Motif::CapturedLoosePiece);
    // The rook moves away, so there is nothing to protect. The reason has to be another one.
    QVERIFY(explanation.better->reason.motif != Motif::PreventsCapture);
    const MoveExplanation covered =
        explainSingle("4k3/8/8/8/8/2b5/6PP/N2Q2K1 w - - 0 1", "d1d5", "cp 500 alt cp 100 pv d1c1 e8e7 h2h3 e7e6",
                      "cp 100 pv c3a1 g1f2 e8e7 d5a5");
    QCOMPARE(covered.better->reason.motif, Motif::PreventsCapture);
    QCOMPARE(writeUci(covered.better->reason.move->move), "c3a1");
    // A check only delays the capture. The knight is still not protected.
    const MoveExplanation checked =
        explainSingle("4k3/8/8/8/8/2b5/6PP/N2Q2K1 w - - 0 1", "d1d5", "cp 500 alt cp 100 pv d1e2 e8f8 a1b3 f8g8",
                      "cp 100 pv c3a1 g1f2 e8e7 d5a5");
    QCOMPARE(checked.punishment->reason.motif, Motif::CapturedLoosePiece);
    QVERIFY(checked.better->reason.motif != Motif::PreventsCapture);
    // The knight hangs after both moves, even if the engine goes on differently.
    const MoveExplanation hanging =
        explainSingle("4k3/8/8/8/8/2b5/6PP/N5K1 w - - 0 1", "g2g3", "cp 300 alt cp -100 pv h2h3 e8e7 a1b3 e7e8",
                      "cp -100 pv c3a1 g1f2 e8e7 f2e3");
    QCOMPARE(hanging.punishment->reason.motif, Motif::CapturedLoosePiece);
    QVERIFY(hanging.better->reason.motif != Motif::PreventsCapture);
}

// What happens after the best move as well is not the fault of the played one.
void TestExplanation::damageAfterBothMoves()
{
    constexpr const char *kFen = "4k3/8/8/3q4/8/1P6/2P1P3/4KN2 b - - 0 1";
    constexpr const char *kAfter = "cp 150 pv f1g3 e7e8 c2c4 d5d8 e1f1";
    const MoveExplanation blamed = explainSingle(kFen, "e8e7", "cp -200 alt cp 150 pv e8d7 f1g3 d7e8 g3f1", kAfter);
    QCOMPARE(blamed.punishment->reason.motif, Motif::LaterThreat);
    const MoveExplanation both = explainSingle(kFen, "e8e7", "cp -200 alt cp 150 pv e8d7 f1g3 d7e8 c2c4 d5d8 e1f1", kAfter);
    QVERIFY(!both.punishment || both.punishment->reason.motif != Motif::LaterThreat);
}

void TestExplanation::sameCaptureIsNoReason()
{
    // 18... Bxg1 has just won a rook. That the better move would have won one as well explains nothing.
    const MoveExplanation explanation = explain(readAnalyzedGame("immortal"), 18, Color::Black);
    QCOMPARE(explanation.reasons.front().motif, Motif::Capture);
    QCOMPARE(explanation.better->reason.material.worth, 0);
}

void TestExplanation::compensationIsNoGain()
{
    // Black takes a knight, but the score says that White has enough for it.
    constexpr const char *kFen = "4k3/pp3ppp/8/8/3N3r/8/PP3PPP/4K3 w - - 0 1";
    constexpr const char *kBest = "cp 100 alt cp 0 pv d4f3 h4h5 e1e2 h5h4";
    const MoveExplanation lost = explainSingle(kFen, "a2a3", kBest, "cp -500 pv a7a6 b2b3 h4d4 e1e2 d4d8 b3b4 d8d7");
    QCOMPARE(lost.punishment->reason.motif, Motif::LaterGain);
    const MoveExplanation paid = explainSingle(kFen, "a2a3", kBest, "cp 0 pv a7a6 b2b3 h4d4 e1e2 d4d8 b3b4 d8d7");
    QVERIFY(!paid.punishment || paid.punishment->reason.motif != Motif::LaterGain);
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

// Nobody can reply any more, so there is no punishment to name.
void TestExplanation::lastPieceTakenWithStalemate()
{
    const MoveExplanation stalemate =
        explainSingle("7k/7P/5Kn1/8/8/8/PP6/8 w - - 0 40", "f6g6", "cp 800 alt cp 800 pv a2a4 g6h4 a4a5 h4f3", "");
    QCOMPARE(stalemate.moveClass, MoveClass::Blunder);
    QCOMPARE(stalemate.reasons.front().motif, Motif::Stalemate);
    QVERIFY(!stalemate.punishment);
    QVERIFY(stalemate.better);
    // Here the last move also gives Black a passed pawn, which no longer matters.
    const MoveExplanation passed =
        explainSingle("7k/8/6K1/8/p1B5/N1n5/1P6/8 w - - 0 40", "b2c3", "cp 900 alt cp 900 pv a3c2 c3d1 b2b4 a4b3", "");
    QCOMPARE(passed.reasons.front().motif, Motif::Stalemate);
    QVERIFY(!passed.punishment);
}

// 15... Qf5 in the Evergreen Game loses a pawn on d3, but the queen that gets chased costs much more.
void TestExplanation::pawnIsNotTheWholeStory()
{
    const auto afterQueenMove = [](const char *after) {
        return explainSingle("1r2k2r/pbppnppp/1bn3q1/4P3/Q1B1N3/B1Pp1N2/P4PPP/R3R1K1 b k - 0 15", "g6f5",
                             "cp 242 alt cp 284 pv d3d2 e4d2 c6d8 d2e4 b7c6 a4c2 d8e6 c4d3 g6h5 f3d4 b6d4 c3d4", after);
    };
    const MoveExplanation much = afterQueenMove("cp 693 pv c4d3 f5e6 e4g5 e6h6 a1d1 e8g8 d3h7 g8h8 d1d7");
    QCOMPARE(much.punishment->reason.motif, Motif::LaterThreat);
    QCOMPARE(writeUci(much.punishment->reason.move->move), "e4g5");
    const MoveExplanation little = afterQueenMove("cp 480 pv c4d3 f5e6 e4g5 e6h6 a1d1 e8g8 d3h7 g8h8 d1d7");
    QCOMPARE(little.punishment->reason.motif, Motif::CapturedLoosePiece);
}

// 29. Qe5 attacks the knight at once. That the better 29. Qc7+ does so later explains nothing.
void TestExplanation::sameThreatAtOnce()
{
    const MoveExplanation explanation =
        explainSingle("4q3/p5kp/1p2Pnp1/3p4/2pP1Q2/1nP3N1/1B4PP/6K1 w - - 0 29", "f4e5",
                      "cp 544 alt cp 307 pv f4c7 g7h8 c7e5 h8g7 b2a3 b3a5 e5c7", "cp 307 pv h7h6 e5c7 g7g8 c7d6 b6b5 d6e5 g8g7");
    QVERIFY(explanation.better->reason.motif != Motif::LaterThreat);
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
