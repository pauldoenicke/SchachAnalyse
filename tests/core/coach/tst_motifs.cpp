// SPDX-License-Identifier: GPL-3.0-or-later
// At least one position for every motif, and one that looks similar but does not show it. The line of the engine is
// part of every case. Moves of historical games come with the evaluation in games/.
#include "../position_from_fen.h"
#include "analyzed_game.h"

#include "core/coach/drawbacks.h"
#include "core/coach/effects.h"

#include <QTest>

using namespace core;

namespace {

// Pieces as letters and squares, for example "wNe5 bQd7"
QString describe(const Reason &reason)
{
    QStringList words;
    for (const PlacedPiece &placed : reason.pieces) {
        static constexpr char letters[] = {'P', 'N', 'B', 'R', 'Q', 'K'};
        words << QStringLiteral("%1%2%3%4")
                     .arg(placed.piece.color == Color::White ? u'w' : u'b')
                     .arg(QLatin1Char(letters[static_cast<int>(placed.piece.type)]))
                     .arg(QLatin1Char(static_cast<char>('a' + placed.square.file())))
                     .arg(placed.square.rank() + 1);
    }
    return words.join(u' ');
}

Move moveFrom(const Position &position, const char *uci)
{
    const std::optional<Move> move = readUci(position, uci);
    if (!move)
        qFatal("Illegal move in test: %s", uci);
    return *move;
}

std::vector<Move> movesFrom(Position position, const QString &line)
{
    std::vector<Move> moves;
    for (const QString &uci : line.split(u' ', Qt::SkipEmptyParts)) {
        moves.push_back(moveFrom(position, qPrintable(uci)));
        position = *position.after(moves.back());
    }
    return moves;
}

QString found(const Effects &effects, Motif motif)
{
    const auto effect = effects.find(motif);
    return effect == effects.end() ? QStringLiteral("nothing") : describe(effect->second);
}

struct GameMove
{
    const char *game;
    std::size_t move;
    Color player;

    std::size_t ply() const { return 2 * move - (player == Color::White ? 1 : 0); }
};

// The positions before a move of a historical game and the line after it
PlayedLine lineOf(const AnalyzedGame &analyzed, std::size_t ply)
{
    const std::vector<Game::NodeId> &line = analyzed.game.mainLine();
    std::vector<Position> earlier;
    for (std::size_t index = ply < 5 ? 0 : ply - 5; index < ply; ++index)
        earlier.push_back(analyzed.game.node(line[index]).position);
    return PlayedLine(earlier, *analyzed.game.node(line[ply]).move, analyzed.evaluations[ply]->line);
}

constexpr Color W = Color::White;
constexpr Color B = Color::Black;
constexpr const char *kNone = "nothing";

} // namespace

class TestMotifs : public QObject
{
    Q_OBJECT

private slots:
    void inHistoricalGames_data();
    void inHistoricalGames();
    void inSinglePositions_data();
    void inSinglePositions();
    void weakenedKing();
    void lostCastling();
    void lostTime();
    void materialAlongTheLine();
};

void TestMotifs::inHistoricalGames_data()
{
    QTest::addColumn<QString>("game");
    QTest::addColumn<int>("ply");
    QTest::addColumn<Motif>("motif");
    QTest::addColumn<QString>("pieces");

    struct Case
    {
        const char *name;
        GameMove move;
        Motif motif;
        const char *pieces;
    };
    const Case cases[] = {
        {"mate", {"opera", 17, W}, Motif::Checkmate, "wRd8 bKe8"},
        {"check is no mate", {"opera", 16, W}, Motif::Checkmate, kNone},
        {"mate next to an empty square is no back-rank mate", {"opera", 17, W}, Motif::BackRankMate, kNone},
        {"forced mate", {"opera", 16, W}, Motif::ForcedMate, ""},
        {"winning without a mate", {"opera", 10, W}, Motif::ForcedMate, kNone},
        {"mate of the other side", {"opera", 16, B}, Motif::ForcedMate, kNone},
        {"sacrifice of a knight", {"opera", 10, W}, Motif::Sacrifice, "wNb5"},
        {"sacrifice of a queen", {"byrne_fischer", 17, B}, Motif::Sacrifice, "bQb6"},
        {"sacrifice of a piece that did not move", {"immortal", 11, W}, Motif::Sacrifice, "wBb5"},
        {"exchange of rooks", {"byrne_fischer", 28, B}, Motif::Sacrifice, kNone},
        {"double attack", {"capablanca_tartakower", 40, W}, Motif::Fork, "wRg7 bPc7 bKg8"},
        {"two attacked pieces that escape", {"immortal", 8, B}, Motif::Fork, kNone},
        {"captured loose pawn", {"immortal", 5, W}, Motif::CapturedLoosePiece, "wBb5 bPb5"},
        {"captured protected bishop", {"capablanca_tartakower", 10, W}, Motif::CapturedLoosePiece, kNone},
        {"captured loose piece without a gain", {"opera", 5, B}, Motif::CapturedLoosePiece, kNone},
        {"material", {"opera", 13, W}, Motif::MaterialGain, ""},
        {"quiet move", {"opera", 1, B}, Motif::MaterialGain, kNone},
        {"capturing back", {"opera", 5, W}, Motif::MaterialGain, kNone},
        {"discovered check", {"byrne_fischer", 20, B}, Motif::DiscoveredCheck, "bNd4 bBc4 wKf1"},
        {"check by the moved piece", {"byrne_fischer", 19, B}, Motif::DiscoveredCheck, kNone},
        {"averted mate", {"opera", 6, B}, Motif::AvertedMate, ""},
        {"no mate was threatened", {"opera", 7, B}, Motif::AvertedMate, kNone},
        {"threatened mate", {"capablanca_tartakower", 39, W}, Motif::MateThreat, ""},
        {"threat without a mate", {"opera", 7, W}, Motif::MateThreat, kNone},
        {"king loses castling", {"immortal", 21, W}, Motif::KingLosesCastling, "bKe8"},
        {"check that can be blocked", {"opera", 11, W}, Motif::KingLosesCastling, kNone},
        {"kingside castling", {"byrne_fischer", 4, B}, Motif::KingsideCastling, "bKg8 bRf8"},
        {"queenside castling", {"opera", 12, W}, Motif::QueensideCastling, "wKc1 wRd1"},
        {"king move", {"immortal", 4, W}, Motif::KingsideCastling, kNone},
        {"attacker captured", {"capablanca_tartakower", 25, B}, Motif::CheckCapturesAttacker, "bQe8 wQe8"},
        {"check blocked", {"opera", 11, B}, Motif::CheckBlocked, "bNd7 wBb5"},
        {"check evaded", {"byrne_fischer", 17, W}, Motif::CheckEvaded, "wKf1"},
        {"king move without a check", {"capablanca_tartakower", 22, W}, Motif::CheckEvaded, kNone},
        {"capturing back on the same square", {"opera", 5, W}, Motif::Recapture, "wQf3 bBf3"},
        {"first capture", {"opera", 4, W}, Motif::Recapture, kNone},
        {"pin to the queen", {"opera", 3, B}, Motif::Pin, "bBg4 wNf3 wQd1"},
        {"pin to the queen by White", {"opera", 9, W}, Motif::Pin, "wBg5 bNf6 bQe7"},
        {"bishop without a target", {"byrne_fischer", 3, B}, Motif::Pin, kNone},
        {"piece moves away", {"immortal", 12, B}, Motif::EscapedAttack, "bQg6"},
        {"queen that is caught in the end", {"immortal", 13, B}, Motif::EscapedAttack, kNone},
        {"piece that is traded at once", {"capablanca_tartakower", 33, B}, Motif::EscapedAttack, kNone},
        {"piece was not attacked", {"byrne_fischer", 9, W}, Motif::EscapedAttack, kNone},
        {"interrupted protection", {"immortal", 19, W}, Motif::Interference, "wPe5 bQb2 bPg7"},
        {"pawn next to the line", {"immortal", 12, W}, Motif::Interference, kNone},
        {"two threats of one piece", {"immortal", 8, B}, Motif::DoubleThreat, "bQg5 wNh4 wBb5"},
        {"two threats together", {"opera", 7, W}, Motif::SeveralThreats, "bPf7 bPb7"},
        {"one threat", {"opera", 2, W}, Motif::Threat, "wNf3 bPe5"},
        {"attack on a protected piece", {"capablanca_tartakower", 15, W}, Motif::Threat, kNone},
        {"threat of a piece behind", {"byrne_fischer", 6, W}, Motif::CaptureThreat, "bPd5"},
        {"protected pawn", {"opera", 2, B}, Motif::Protection, "bPd6 bPe5"},
        {"nothing to protect", {"opera", 8, W}, Motif::Protection, kNone},
        {"pawn between attacker and target", {"capablanca_tartakower", 20, B}, Motif::BlockedAttack, "bPg6 wQe4 bPh7"},
        {"pawn beside the attack", {"capablanca_tartakower", 21, W}, Motif::BlockedAttack, kNone},
        {"trade that simplifies", {"byrne_fischer", 28, B}, Motif::SimplifyingTrade, "bRe1 wRe1"},
        {"trade with equal material", {"capablanca_tartakower", 10, W}, Motif::SimplifyingTrade, kNone},
        {"trade", {"capablanca_tartakower", 10, W}, Motif::Trade, "wBe7 bBe7"},
        {"captured pawn", {"opera", 5, B}, Motif::Trade, kNone},
        {"passed pawn that is captured at once", {"capablanca_tartakower", 19, B}, Motif::NewPassedPawn, kNone},
        {"advanced passed pawn", {"capablanca_tartakower", 37, W}, Motif::AdvancedPassedPawn, "wPg6"},
        {"pawn that can be stopped", {"capablanca_tartakower", 27, W}, Motif::AdvancedPassedPawn, kNone},
        {"development", {"byrne_fischer", 1, W}, Motif::Development, "wNf3"},
        {"second move of a knight", {"opera", 10, W}, Motif::Development, kNone},
        {"pawn in the center", {"opera", 1, W}, Motif::CenterPawn, "wPe4"},
        {"pawn beside the center", {"byrne_fischer", 2, W}, Motif::CenterPawn, kNone},
        {"way for one piece", {"immortal", 4, B}, Motif::OpenedLine, "bPb5 bBc8"},
        {"way for two pieces", {"capablanca_tartakower", 1, B}, Motif::OpenedLines, "bPe6 bQd8 bBf8"},
        {"pawn at the edge", {"capablanca_tartakower", 12, W}, Motif::OpenedLine, kNone},
        {"pawn controls the center", {"byrne_fischer", 2, W}, Motif::CenterControl, "wPc4"},
        {"pawn away from the center", {"capablanca_tartakower", 12, W}, Motif::CenterControl, kNone},
        {"space on the wing", {"capablanca_tartakower", 12, W}, Motif::WingPawn, "wPa4"},
        {"small step", {"byrne_fischer", 26, W}, Motif::WingPawn, kNone},
        {"king next to the passed pawn", {"capablanca_tartakower", 38, W}, Motif::KingSupportsPawn, "wKg5 wPg6"},
        {"king far from the pawn", {"capablanca_tartakower", 22, W}, Motif::KingSupportsPawn, kNone},
        {"rook on the seventh rank", {"capablanca_tartakower", 30, W}, Motif::SeventhRank, "wRh7"},
        {"rook on the first rank", {"opera", 14, W}, Motif::SeventhRank, kNone},
        {"open file", {"opera", 14, W}, Motif::OpenFile, "wRd1"},
        {"half-open file is not open", {"capablanca_tartakower", 14, W}, Motif::OpenFile, kNone},
        {"half-open file", {"capablanca_tartakower", 14, W}, Motif::HalfOpenFile, "wRb1"},
        {"file with an own pawn", {"capablanca_tartakower", 18, W}, Motif::HalfOpenFile, kNone},
        {"rook behind a pawn", {"capablanca_tartakower", 18, W}, Motif::RookBehindPawn, "wRe1 wPe3"},
        {"rook without a pawn", {"opera", 14, W}, Motif::RookBehindPawn, kNone},
        {"connected rooks", {"capablanca_tartakower", 9, W}, Motif::ConnectedRooks, "wRa1 wRf1"},
        {"rooks with a piece between them", {"capablanca_tartakower", 8, W}, Motif::ConnectedRooks, kNone},
        {"taken square", {"opera", 8, B}, Motif::TakenSquare, "bPc6 wNc3"},
        {"square without interest", {"byrne_fischer", 2, W}, Motif::TakenSquare, kNone},
        {"way out for the king", {"byrne_fischer", 26, W}, Motif::EscapeSquare, "wKg1"},
        {"king already has a way out", {"capablanca_tartakower", 23, W}, Motif::EscapeSquare, kNone},
        {"only one reply", {"byrne_fischer", 36, B}, Motif::SingleReply, ""},
        {"several replies", {"opera", 2, W}, Motif::SingleReply, kNone},
        {"capture", {"opera", 5, B}, Motif::Capture, "bPe5 wPe5"},
        {"no capture", {"opera", 2, B}, Motif::Capture, kNone},
        {"check", {"opera", 11, W}, Motif::Check, "wBb5 bKe8"},
        {"no check", {"opera", 9, W}, Motif::Check, kNone},
        {"pressure", {"capablanca_tartakower", 15, W}, Motif::Pressure, "wQh3 bPh7"},
        {"no contact", {"opera", 1, W}, Motif::Pressure, kNone},
        {"support", {"capablanca_tartakower", 21, W}, Motif::Support, "wPg3 wPf4"},
        {"nothing to support", {"opera", 1, W}, Motif::Support, kNone},
        {"more squares", {"capablanca_tartakower", 17, W}, Motif::MoreActivity, "wQf3"},
        {"hardly more squares", {"capablanca_tartakower", 14, B}, Motif::MoreActivity, kNone},
    };
    for (const Case &row : cases)
        QTest::newRow(row.name) << QString(row.move.game) << static_cast<int>(row.move.ply()) << row.motif << QString(row.pieces);
}

void TestMotifs::inHistoricalGames()
{
    QFETCH(QString, game);
    QFETCH(int, ply);
    QFETCH(Motif, motif);
    QFETCH(QString, pieces);
    const AnalyzedGame analyzed = readAnalyzedGame(game);
    const Effects effects = effectsOf(lineOf(analyzed, ply), {analyzed.evaluations[ply]->score, true});
    QCOMPARE(found(effects, motif), pieces);
}

void TestMotifs::inSinglePositions_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QString>("line"); // begins with the move itself
    QTest::addColumn<Motif>("motif");
    QTest::addColumn<QString>("pieces");

    struct Case
    {
        const char *name;
        const char *fen;
        const char *line;
        Motif motif;
        const char *pieces;
    };
    const Case cases[] = {
        {"back-rank mate", "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "d1d8", Motif::BackRankMate, "wRd8 bKg8"},
        {"stalemate", "7k/8/6K1/8/8/8/8/5Q2 w - - 0 1", "f1f7", Motif::Stalemate, "bKh8"},
        {"mate instead of stalemate", "7k/8/6K1/8/8/8/8/5Q2 w - - 0 1", "f1f8", Motif::Stalemate, kNone},
        {"promotion", "8/P6k/8/8/8/8/7K/8 w - - 0 1", "a7a8q h7g6", Motif::Promotion, "wQa8"},
        {"pawn before the promotion", "8/8/P6k/8/8/8/7K/8 w - - 0 1", "a6a7 h6g6", Motif::Promotion, kNone},
        {"fork by a knight", "r3k3/pp6/8/1N6/8/8/PP6/4K3 w - - 0 1", "b5c7 e8d7 c7a8", Motif::Fork, "wNc7 bRa8 bKe8"},
        // Blackburne trap: the knight attacks queen and rook, but Black has the better reply.
        {"fork that wins nothing", "r1b1kbnr/pppp1ppp/8/4N1q1/2BnP3/8/PPPP1PPP/RNBQK2R w KQkq - 1 5",
         "e5f7 g5g2 h1f1 g2e4 c4e2 d4f3", Motif::Fork, kNone},
        {"fork of a protected piece", "4k3/1p6/r7/1p6/3N4/8/PP6/4K3 w - - 0 1", "d4c6 a6c6", Motif::Fork, kNone},
        // Trap in the French Defense
        {"discovered attack", "r1b1kbnr/pp3ppp/4p3/3pP3/3q4/3B4/PP3PPP/RNBQK2R w KQkq - 0 9", "d3b5 c8d7 d1d4",
         Motif::DiscoveredAttack, "wBb5 wQd1 bQd4"},
        {"discovered attack that the queen escapes", "r3kbnr/pp1b1ppp/4p3/3pP3/3q4/3B4/PP3PPP/RNBQ1RK1 w kq - 0 10",
         "d3c2 d4e5 b1c3", Motif::DiscoveredAttack, kNone},
        {"skewer", "4k2q/8/8/8/8/8/8/R3K3 w Q - 0 1", "a1a8 e8d7 a8h8", Motif::Skewer, "wRa8 bKe8 bQh8"},
        {"skewer of a protected piece", "5k1r/7p/8/8/8/8/8/R3K3 w Q - 0 1", "a1a8 f8g7 a8h8 g7h8", Motif::Skewer, kNone},
        {"captured queen that also protected", "3q1rk1/6pp/8/8/8/8/6PP/3R1RK1 w - - 0 1", "d1d8 f8d8", Motif::RemovedDefender, kNone},
        {"piece with a second protector", "5k2/pp4pp/2nb4/1B2b3/8/5N2/PP3PPP/6K1 w - - 0 1", "b5c6 b7c6 f3e5 d6e5",
         Motif::RemovedDefender, kNone},
        {"captured defender", "5k2/pp4pp/2n5/1B2b3/8/5N2/PP3PPP/6K1 w - - 0 1", "b5c6 b7c6 f3e5",
         Motif::RemovedDefender, "bNc6 bBe5"},
        {"captured defender retaken by a rook", "5k2/pp4pp/2nr4/1B2b3/8/5N2/PP3PPP/6K1 w - - 0 1", "b5c6 d6c6 f3e5",
         Motif::RemovedDefender, "bNc6 bBe5"},
        {"defender with two duties", "1n1r2k1/5ppp/8/3b4/5B2/8/5PBP/6K1 w - - 0 1", "g2d5 d8d5 f4b8",
         Motif::OverloadedDefender, "bRd8 bBd5 bNb8"},
        {"second defender", "rn1r2k1/5ppp/8/3b4/5B2/8/5PBP/6K1 w - - 0 1", "g2d5 d8d5 f4b8 a8b8",
         Motif::OverloadedDefender, kNone},
        // Reti - Tartakower 1910
        {"double check", "rnbk1b1r/pp3ppp/2p5/4q3/4n3/8/PPPB1PPP/2KR1BNR w - - 0 10", "d2g5 d8c7 g5d8",
         Motif::DoubleCheck, "wRd1 wBg5 bKd8"},
        {"check without a second one", "rnb1kb1r/pp3ppp/2p5/4q3/4n3/3Q4/PPPB1PPP/2KR1BNR w kq - 0 9", "d3d8 e8d8 d2g5",
         Motif::DoubleCheck, kNone},
        // Legal's mate: the knight simply leaves.
        {"pin that does not hold", "rnbqkbnr/ppp2p1p/3p2p1/4p3/2B1P3/2N2N2/PPPP1PPP/R1BQK2R b KQkq - 0 4",
         "c8g4 f3e5 d6e5 d1g4", Motif::Pin, kNone},
        {"pin to the king", "4k3/pp3ppp/2n5/8/8/8/PP3PPP/4KB2 w - - 0 1", "f1b5 e8d7", Motif::Pin, "wBb5 bNc6 bKe8"},
        {"piece that can take its attacker", "4k3/pp3ppp/2b5/8/P7/8/1P3PPP/4KB2 w - - 0 1", "f1b5 c6b5 a4b5",
         Motif::Pin, kNone},
        {"attacked piece with a protector", "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
         "f1b5 a7a6", Motif::Threat, kNone},
        {"new passed pawn", "4k3/8/1p6/2P5/8/8/8/4K3 w - - 0 1", "c5c6 e8d8", Motif::NewPassedPawn, "wPc6"},
        {"active king", "4k3/4p3/8/8/8/8/4P3/4K3 w - - 0 1", "e1d2 e8d7", Motif::ActiveKing, "wKd2"},
        {"king move with queens", "3qk3/4p3/8/8/8/8/4P3/3QK3 w - - 0 1", "e1f2 e8f7", Motif::ActiveKing, kNone},
        {"offer to trade queens", "3qk3/4p3/8/8/8/8/4P3/Q3K3 w - - 0 1", "a1d4 d8d4", Motif::QueenTradeOffer, kNone},
        {"protected offer to trade queens", "3qk3/4p3/8/8/8/4K3/4P3/Q7 w - - 0 1", "a1d4 d8d4 e3d4",
         Motif::QueenTradeOffer, "wQd4 bQd8"},
        // En passant
        {"captured in passing", "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2", "e5d6 e8d7 e1d2", Motif::Capture, "wPd6 bPd5"},
    };
    for (const Case &row : cases)
        QTest::newRow(row.name) << QString(row.fen) << QString(row.line) << row.motif << QString(row.pieces);
}

void TestMotifs::inSinglePositions()
{
    QFETCH(QString, fen);
    QFETCH(QString, line);
    QFETCH(Motif, motif);
    QFETCH(QString, pieces);
    const Position position = positionFromFen(fen.toStdString());
    const std::vector<Move> moves = movesFrom(position, line);
    const PlayedLine played(std::vector{position}, moves.front(), std::span(moves).subspan(1));
    QCOMPARE(found(effectsOf(played, {Centipawns{0}, true}), motif), pieces);
}

void TestMotifs::weakenedKing()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    const std::optional<Reason> weakened = findWeakenedKing(lineOf(opera, 20)); // 10... cxb5 11. Bxb5+
    QVERIFY(weakened);
    QCOMPARE(describe(*weakened), "bKe8 bPb5");
    QCOMPARE(writeUci(weakened->move->move), "c4b5");
    QVERIFY(!findWeakenedKing(lineOf(opera, 18))); // 9... b5 allows no check.
    // The check on b5 was possible before the pawn move as well.
    const Position position = positionFromFen("4k3/7p/8/8/8/8/8/4KB2 b - - 0 1");
    const std::vector<Move> moves = movesFrom(position, "h7h6 f1b5 e8f8");
    QVERIFY(!findWeakenedKing(PlayedLine(std::vector{position}, moves.front(), std::span(moves).subspan(1))));
}

void TestMotifs::lostCastling()
{
    const auto after = [](const char *fen, const char *uci) {
        const Position position = positionFromFen(fen);
        return findLostCastling(PlayedLine(std::vector{position}, moveFrom(position, uci), {}));
    };
    constexpr const char *kBothSides = "r2qk2r/pppppppp/8/8/8/8/PPPPPPPP/R2QK2R w KQkq - 0 1";
    QVERIFY(after("r2qk2r/pppppppp/8/8/8/4P3/PPPP1PPP/R2QK2R w KQkq - 0 1", "e1e2"));
    QVERIFY(!after(kBothSides, "e1g1")); // castling itself
    QVERIFY(!after(kBothSides, "h1g1")); // still possible on the other side
    QVERIFY(!after("r3k2r/pppppppp/8/8/8/4P3/PPPP1PPP/R2QK2R w KQkq - 0 1", "e1e2")); // no queen left to fear
}

void TestMotifs::lostTime()
{
    const AnalyzedGame immortal = readAnalyzedGame("immortal");
    const auto bestInsteadOf = [&](std::size_t ply) {
        const std::vector<Move> &best = immortal.evaluations[ply - 1]->line;
        return PlayedLine(std::vector{immortal.game.node(immortal.game.mainLine()[ply - 1]).position}, best.front(),
                          std::span(best).subspan(1));
    };
    const std::optional<Reason> lost = findLostTime(lineOf(immortal, 14), bestInsteadOf(14)); // 7... Nh5
    QVERIFY(lost);
    QCOMPARE(describe(*lost), "bNh5");
    QCOMPARE(lost->number, 3);
    QVERIFY(!findLostTime(lineOf(immortal, 11), bestInsteadOf(11))); // 6. Nf3 develops.
    QVERIFY(!findLostTime(lineOf(immortal, 12), bestInsteadOf(12))); // 6... Qh6 escapes an attack.
}

void TestMotifs::materialAlongTheLine()
{
    using Amount = MaterialGain::Amount;
    const auto gain = [](const char *fen, const char *line) {
        const Position position = positionFromFen(fen);
        const std::vector<Move> moves = movesFrom(position, line);
        return PlayedLine(std::vector{position}, moves.front(), std::span(moves).subspan(1)).gain();
    };
    QCOMPARE(gain("4k3/8/8/3p4/8/8/8/3RK3 w - - 0 1", "d1d5").amount, Amount::Pawn);
    QCOMPARE(gain("3rk3/8/8/3n4/8/8/8/3RK3 w - - 0 1", "d1d5").amount, Amount::None); // The rook is taken back.
    QCOMPARE(gain("4k3/8/2p5/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5 c6d5").amount, Amount::Exchange);
    QCOMPARE(gain("4k3/8/2p5/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5").amount, Amount::Other); // The reply is missing.
    QCOMPARE(gain("4k3/8/2p5/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5").pawns, 2);
    QCOMPARE(gain("4k3/8/8/3q4/8/1B6/8/4K3 w - - 0 1", "b3d5").amount, Amount::Queen);
    QCOMPARE(gain("4k3/8/8/3n4/8/1B6/8/4K3 w - - 0 1", "b3d5").amount, Amount::MinorPiece);
    QCOMPARE(gain("4k3/8/8/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5").amount, Amount::Rook);
}

Q_DECLARE_METATYPE(Motif)
QTEST_GUILESS_MAIN(TestMotifs)
#include "tst_motifs.moc"
