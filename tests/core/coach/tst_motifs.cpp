// SPDX-License-Identifier: GPL-3.0-or-later
// At least one position for every motif, and one that looks similar but does not show it. The line of the engine is
// part of every case. Moves of historical games come with the evaluation in games/.
#include "../position_from_fen.h"
#include "analyzed_game.h"

#include "core/coach/consequences.h"
#include "core/coach/drawbacks.h"
#include "core/coach/effects.h"

#include <QTest>

using namespace core;

Q_DECLARE_METATYPE(Motif)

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
    void consequences_data();
    void consequences();
    void doubledPawns();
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
        {"material", {"immortal", 15, W}, Motif::MaterialGain, ""},
        {"quiet move", {"opera", 1, B}, Motif::MaterialGain, kNone},
        {"gain long after the capture", {"opera", 13, W}, Motif::MaterialGain, kNone},
        {"gain that follows", {"opera", 13, W}, Motif::LaterGain, ""},
        {"nothing follows", {"opera", 8, W}, Motif::LaterGain, kNone},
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
        {"offered pawn", {"immortal", 2, W}, Motif::OfferedPawn, "wPf4"},
        {"protected pawn is no offer", {"opera", 3, W}, Motif::OfferedPawn, kNone},
        {"advanced passed pawn", {"capablanca_tartakower", 37, W}, Motif::AdvancedPassedPawn, "wPg6"},
        {"pawn that can be stopped", {"capablanca_tartakower", 27, W}, Motif::AdvancedPassedPawn, kNone},
        {"development", {"byrne_fischer", 1, W}, Motif::Development, "wNf3"},
        {"second move of a knight", {"opera", 10, W}, Motif::Development, kNone},
        {"pawn in the center", {"opera", 1, W}, Motif::CenterPawn, "wPe4"},
        {"pawn beside the center", {"byrne_fischer", 2, W}, Motif::CenterPawn, kNone},
        {"way for one piece", {"opera", 2, B}, Motif::OpenedLines, "bPd6 bBc8"},
        {"way for two pieces", {"capablanca_tartakower", 1, B}, Motif::OpenedLines, "bPe6 bQd8 bBf8"},
        {"way behind a pawn that is lost", {"immortal", 4, B}, Motif::OpenedLines, kNone},
        {"pawn at the edge", {"capablanca_tartakower", 12, W}, Motif::OpenedLines, kNone},
        {"pawn controls the center", {"byrne_fischer", 2, W}, Motif::CenterControl, "wPc4"},
        {"pawn away from the center", {"capablanca_tartakower", 12, W}, Motif::CenterControl, kNone},
        {"king next to the passed pawn", {"capablanca_tartakower", 38, W}, Motif::KingSupportsPawn, "wKg5 wPg6"},
        {"king far from the pawn", {"capablanca_tartakower", 22, W}, Motif::KingSupportsPawn, kNone},
        {"king in front of the passed pawn", {"capablanca_tartakower", 39, B}, Motif::StopsPassedPawn, "bKg8 wPg6"},
        {"king beside the passed pawn", {"capablanca_tartakower", 43, W}, Motif::StopsPassedPawn, kNone},
        {"rook on the seventh rank", {"capablanca_tartakower", 30, W}, Motif::SeventhRank, "wRh7"},
        {"rook on the first rank", {"opera", 14, W}, Motif::SeventhRank, kNone},
        {"open file", {"opera", 14, W}, Motif::OpenFile, "wRd1"},
        {"half-open file is not open", {"capablanca_tartakower", 14, W}, Motif::OpenFile, kNone},
        {"half-open file", {"capablanca_tartakower", 14, W}, Motif::HalfOpenFile, "wRb1"},
        {"file with an own pawn", {"capablanca_tartakower", 18, W}, Motif::HalfOpenFile, kNone},
        {"connected rooks", {"capablanca_tartakower", 9, W}, Motif::ConnectedRooks, "wRa1 wRf1"},
        {"rooks with a piece between them", {"capablanca_tartakower", 8, W}, Motif::ConnectedRooks, kNone},
        {"taken square", {"opera", 8, B}, Motif::TakenSquare, "bPc6 wNc3"},
        {"squares that no piece could reach", {"opera", 1, W}, Motif::TakenSquare, kNone},
        {"way out for the king", {"byrne_fischer", 26, W}, Motif::EscapeSquare, "wKg1"},
        {"castling comes next", {"byrne_fischer", 15, W}, Motif::PreparesCastling, ""},
        {"castling was possible before", {"byrne_fischer", 16, W}, Motif::PreparesCastling, kNone},
        {"next move became possible", {"byrne_fischer", 7, B}, Motif::Preparation, ""},
        {"next move was possible before", {"opera", 2, W}, Motif::Preparation, kNone},
        {"attack on a pinned rook", {"opera", 14, W}, Motif::AttacksPinnedPiece, "wRd1 bRd7"},
        {"attack on a free piece", {"opera", 9, B}, Motif::AttacksPinnedPiece, kNone},
        {"pin released by the queen", {"opera", 14, B}, Motif::ReleasedPin, "bNf6"},
        {"pin stays", {"opera", 10, B}, Motif::ReleasedPin, kNone},
        {"pawn asks a pawn", {"capablanca_tartakower", 19, W}, Motif::PawnLever, "wPe4 bPf5"},
        {"pawn without contact", {"opera", 1, W}, Motif::PawnLever, kNone},
        {"knight in the center", {"immortal", 17, W}, Motif::CentralKnight, "wNd5"},
        {"knight beside the center", {"opera", 2, W}, Motif::CentralKnight, kNone},
        {"covered pawn", {"opera", 8, W}, Motif::CoversPiece, "wNc3 wPe4"},
        {"pawn that was covered before", {"opera", 9, W}, Motif::CoversPiece, kNone},
        {"king already has a way out", {"capablanca_tartakower", 23, W}, Motif::EscapeSquare, kNone},
        {"capture", {"opera", 5, B}, Motif::Capture, "bPe5 wPe5"},
        {"no capture", {"opera", 2, B}, Motif::Capture, kNone},
        {"check", {"opera", 11, W}, Motif::Check, "wBb5 bKe8"},
        {"no check", {"opera", 9, W}, Motif::Check, kNone},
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
        {"offer to trade queens", "3qk3/4p3/8/8/8/8/4P3/Q3K3 w - - 0 1", "a1d4 d8d4", Motif::TradeOffer, kNone},
        {"protected offer to trade queens", "3qk3/4p3/8/8/8/4K3/4P3/Q7 w - - 0 1", "a1d4 d8d4 e3d4",
         Motif::TradeOffer, "wQd4 bQd8"},
        {"offer to trade rooks", "3rk3/8/8/8/8/8/8/R3K3 w - - 0 1", "a1d1 d8d1 e1d1", Motif::TradeOffer, "wRd1 bRd8"},
        {"rook without protection", "3rk3/8/8/8/8/8/8/R5K1 w - - 0 1", "a1d1 d8d1", Motif::TradeOffer, kNone},
        // The bishop on b5 can be taken.
        {"pin by a piece that hangs", "4k3/1p3ppp/p1n5/8/8/8/PP3PPP/4KB2 w - - 0 1", "f1b5 a6b5", Motif::Pin, kNone},
        // The bishop was already attacked by the queen before the rook came as well.
        {"target that could be taken before", "4k3/8/8/3b4/8/8/3Q4/R3K3 w - - 0 1", "a1a5 d5f7", Motif::Threat, kNone},
        {"target attacked for the first time", "4k3/8/8/3b4/8/8/8/R5K1 w - - 0 1", "a1a5 d5f7", Motif::Threat, "wRa5 bBd5"},
        // Protected, but attacked by a pawn, so it is lost all the same.
        {"piece that still hangs", "4k3/8/8/2p5/3N4/8/8/2B1K3 w - - 0 1", "c1e3 c5d4 e3d4", Motif::Protection, kNone},
        {"way out without any danger", "3k4/8/8/8/8/8/5PPP/6K1 w - - 0 1", "h2h3 d8e7", Motif::EscapeSquare, kNone},
        {"way out against a rook", "3rk3/8/8/8/8/8/5PPP/6K1 w - - 0 1", "h2h3 d8d1 g1h2", Motif::EscapeSquare, "wKg1"},
        {"second way out", "3rk3/8/8/8/8/6P1/5P1P/6K1 w - - 0 1", "h2h3 d8d1 g1g2", Motif::EscapeSquare, kNone},
        // Whoever answers a check and leaves a rook hanging has not offered it.
        {"rook left behind in check", "4r1k1/2b2pp1/p3pN2/P1Pp1b2/3P4/4P2q/1r2B3/2R2RK1 b - - 0 32", "g8h8 f1f2",
         Motif::Sacrifice, kNone},
        {"rook behind a passed pawn", "6k1/8/8/1P6/8/8/6P1/R5K1 w - - 0 1", "a1b1 g8f7", Motif::RookBehindPassedPawn, "wRb1 wPb5"},
        {"rook beside a passed pawn", "6k1/8/8/1P6/8/8/6P1/R5K1 w - - 0 1", "a1a5 g8f7", Motif::RookBehindPassedPawn, kNone},
        {"rooks on one file", "3r2k1/5ppp/8/8/8/8/3R1PPP/R5K1 w - - 0 1", "a1d1 d8d2 d1d2", Motif::DoubledRooks, "wRd1 wRd2"},
        {"rooks on two files", "3r2k1/5ppp/8/8/8/8/3R1PPP/R5K1 w - - 0 1", "a1a7 d8d2", Motif::DoubledRooks, kNone},
        {"queen looks at the king", "r5k1/5ppp/8/8/8/8/5PPP/R2Q2K1 w - - 0 1", "d1g4 a8d8", Motif::AimsAtKing, kNone},
        {"rook that could take its attacker", "r3k3/6pp/R1p1pq2/1b6/1P1PP2b/1p3P2/1N3P2/2B2RK1 b - - 0 22", "a8c8 a6a1", Motif::EscapedAttack,
         kNone},
        {"knight that is traded at once", "rn2k2r/2p1qpp1/p2bpn1p/Pp1p1b2/1P1P4/2P1PN1P/3N1PP1/R1BQKB1R w KQkq - 2 10",
         "f3e5 d6e5 d4e5 f6e4", Motif::AimsAtKing, kNone},
        {"knight that stays", "rn2k2r/2p1qpp1/p2bpn1p/Pp1p1b2/1P1P4/2P1PN1P/3N1PP1/R1BQKB1R w KQkq - 2 10",
         "f3e5 e8g8 f1d3 f5d3", Motif::AimsAtKing, "wNe5 bKe8"},
        {"queen looks at two squares", "r5k1/5ppp/8/8/8/3B4/5PPP/R2Q2K1 w - - 0 1", "d1h5 a8d8", Motif::AimsAtKing, "wQh5 bKg8"},
        {"pawn storm", "r4rk1/ppp2ppp/8/8/8/5P2/PPP3PP/1KR4R w - - 0 21", "g2g4 a8d8", Motif::PawnStorm, "wPg4 bKg8"},
        {"pawn in front of the own king", "r4rk1/ppp2ppp/8/8/8/5P2/PPP3PP/2R2RK1 w - - 0 21", "g2g4 a8d8", Motif::PawnStorm, kNone},
        {"opposition", "8/8/3k4/8/8/4K3/4P3/8 w - - 0 1", "e3d4 d6e6 d4e4 e6d6", Motif::Opposition, "wKd4 bKd6"},
        {"opponent moves a pawn", "8/7p/3k4/8/8/4K3/4P3/8 w - - 0 1", "e3d4 h7h5", Motif::Opposition, kNone},
        {"king on its way to a pawn", "8/8/8/p5k1/8/8/1K6/8 w - - 0 1", "b2b3 g5f5 b3a4 f5e5 a4a5", Motif::KingHeadsForPawn, "wKb3 bPa5"},
        {"king moves away from the pawn", "8/8/8/p5k1/8/8/1K6/8 w - - 0 1", "b2c2 g5f5 c2b3 f5e5 b3a4 e5d5 a4a5",
         Motif::KingHeadsForPawn, kNone},
        {"rook prepares an advance", "3r2k1/5ppp/4p3/3p4/8/4P3/3P1PPP/R5K1 w - - 0 1", "a1d1 g8f8 d2d4", Motif::SupportsAdvance, kNone},
        {"piece prepares an advance", "3rr1k1/5ppp/8/3p4/8/2N5/4PPPP/R5K1 w - - 0 1", "a1e1 g8f8 e2e4", Motif::SupportsAdvance, "wRe1"},
        // Two moves later: a4 first, then b5.
        {"pawn prepares an advance", "4k3/8/p7/8/1P6/P7/8/4K3 w - - 0 1", "a3a4 e8d7 e1d2 d7c6 b4b5", Motif::SupportsAdvance, "wPa4"},
        // By then, a knight stands where the pawn was.
        {"other piece prepares an advance", "4k3/8/8/4p3/8/1P3N2/3P4/4K3 w - - 0 1", "d2d4 e5d4 f3d4 e8d7 b3b4", Motif::SupportsAdvance,
         kNone},
        {"bishop on its way", "3r2k1/5ppp/8/8/8/8/2B2PPP/6K1 w - - 0 1", "c2d1 g8f8 g2g3 f8g8 d1f3", Motif::Route, "wBd1"},
        {"king that walks back", "4k3/8/8/p7/P7/8/4K3/8 w - - 0 1", "e2e1 e8e7 e1d1", Motif::Route, kNone},
        {"knight on its way", "6k1/5ppp/8/8/8/8/5PPP/6KN w - - 0 1", "h1g3 g8f8 g3e4", Motif::Route, "wNg3"},
        {"knight that could go there at once", "6k1/5ppp/8/8/8/8/5PPP/6KN w - - 0 1", "h1g3 g8f8 g3h1", Motif::Route, kNone},
        // The new queen did not stand on the board before.
        {"promotion opens no line", "8/P6k/8/8/8/8/7K/8 w - - 0 1", "a7a8q h7g6", Motif::OpenedLines, kNone},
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

void TestMotifs::consequences_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QString>("line");
    QTest::addColumn<bool>("forPlayer");
    QTest::addColumn<Motif>("motif");
    QTest::addColumn<QString>("pieces"); // and the move, if there is one

    struct Case
    {
        const char *name;
        const char *fen;
        const char *line;
        bool forPlayer;
        Motif motif;
        const char *pieces;
    };
    const Case cases[] = {
        // Black attacks the knight and takes it two moves later.
        {"piece that falls later", "4k3/pp6/8/8/3N3r/8/PP6/4K3 w - - 0 1", "a2a3 a7a6 b2b3 h4d4 e1e2 d4d8 b3b4 d8d7", false,
         Motif::LaterGain, " h4d4"},
        {"piece that is taken back", "4k3/pp6/8/8/3N3r/2P5/PP6/4K3 w - - 0 1", "a2a3 a7a6 b2b3 h4d4 c3d4 e8d7 e1e2 d7d6", false,
         Motif::LaterGain, kNone},
        // The line ends before anybody could see whether the knight is really lost.
        {"gain at the very end", "4k3/pp6/8/8/3N3r/8/PP5P/4K3 w - - 0 1", "a2a3 h4h2 b2b3 h2h4 b3b4 h4d4 a3a4", false,
         Motif::LaterGain, " h4h2"},
        {"piece that the player wins", "4k3/pp6/8/8/3n3R/8/PP6/4K3 w - - 0 1", "h4h7 a7a6 h7h4 b7b6 h4d4 e8e7 d4d1 e7e6 d1d2 e6e5", true,
         Motif::LaterGain, " h4d4"},
        {"piece attacked with the second move", "4k3/pp3p2/8/8/8/2N5/PP6/4K3 b - - 0 1", "f7f5 c3d5 e8d8 d5f6 d8e7 f6d5", false,
         Motif::LaterThreat, kNone},
        {"pawn attacked with the second move", "4k3/8/6p1/8/8/8/P7/2N1K3 b - - 0 1", "e8f8 c1d3 f8e8 d3e5 e8f8 e5f3", false,
         Motif::LaterThreat, kNone},
        {"queen attacked with the second move", "r3k3/8/8/3q4/8/8/2P1P3/R3KN2 b - - 0 1", "a8b8 f1g3 b8a8 c2c4 d5d8 e1f1", false,
         Motif::LaterThreat, "wPc4 bQd5 c2c4"},
        {"mate threatened later", "6k1/5ppp/8/8/8/8/P4PPP/3QR1K1 b - - 0 1", "h7h6 a2a3 h6h5 d1d3 g7g6", false, Motif::LaterMateThreat, "d1d3"},
        {"mate that is no longer possible", "6k1/5ppp/8/8/8/8/P4PPP/3QR1K1 b - - 0 1", "g7g6 a2a3 g8g7 d1d3 g7f8", false, Motif::LaterMateThreat,
         kNone},
        {"several checks", "r3k3/8/8/8/8/8/3Q4/4K3 b - - 0 1", "a8a7 d2e3 e8d8 e3a7", false, Motif::KingHunt, kNone},
        // Black only offers the queens, and White has one check to answer.
        {"check that trades queens", "rn2kb1r/p3qppp/2p2n2/1N2p1B1/2B1P3/1Q6/PPP2PPP/R3K2R b KQkq - 0 10",
         "e7b4 b3b4 f8b4 c2c3 c6b5 c4b5 e8e7", true, Motif::KingHunt, kNone},
        {"two checks with quiet moves between them", "4q3/p5kp/1p2Pnp1/3p4/2pP1Q2/1nP3N1/1B4PP/6K1 w - - 0 29",
         "f4c7 g7h8 c7e5 h8g7 b2a3 b3a5 e5c7", true, Motif::KingHunt, kNone},
        {"check that trades pieces does not count", "4k3/8/1b6/8/8/3N4/8/R5QK w - - 0 1", "a1a8 e8d7 d3c5 b6c5 g1g4 d7d6 a8a1 d6e5",
         true, Motif::KingHunt, kNone},
        {"sacrifices that draw the king out", "1r2k1r1/pbppnp1p/1bn2P2/8/Q7/B1PB1q2/P4PPP/3RR1K1 w - - 0 20",
         "e1e7 c6e7 a4d7 e8d7 d3f5 d7e8 f5d7 e8f8", true, Motif::KingHunt, "bKe8 e1e7"},
        {"king that gets no rest", "4k3/8/8/8/8/8/3Q4/4K3 b - - 0 1", "e8f8 d2d8 f8f7 d8d7 f7f6 d7d6", false, Motif::KingHunt,
         "bKf8 d2d8"},
        {"castling that is lost", "r3k2r/pp3ppp/8/8/8/3Q4/PP3PPP/4K3 b kq - 0 1", "h7h6 d3b5 e8f8 b5b7", false,
         Motif::LaterCastlingLoss, "bKf8 d3b5"},
        {"check that is blocked", "r1b1k2r/pp3ppp/8/8/8/3Q4/PP3PPP/4K3 b kq - 0 1", "h7h6 d3b5 c8d7", false, Motif::LaterCastlingLoss,
         kNone},
        {"pawn that becomes passed", "4k3/8/5p2/4n1P1/8/3P4/8/4K3 b - - 0 1", "e5d3 e1e2 d3f4 e2f3 f6g5", false,
         Motif::LaterPassedPawn, kNone},
        {"trade that leaves a passed pawn", "4k3/8/6p1/5n2/5BP1/8/8/4K3 b - - 0 1", "e8e7 g4f5 e7f7 e1e2 f7f8 f5g6", false,
         Motif::LaterPassedPawn, "wPg6 f5g6"},
        {"only kings and pawns", "4k3/pp3p2/4p3/3n4/8/1B6/PP3P2/4K3 b - - 0 1", "a7a6 b3d5 e6d5 e1e2 e8e7", false,
         Motif::LaterPawnEndgame, "e6d5"},
        {"last piece, but stalemate", "7k/7P/5Kn1/8/8/8/PP6/8 w - - 0 40", "f6g6", true, Motif::LaterPawnEndgame, kNone},
        {"knights stay on the board", "4k3/pp3p2/4p3/3n4/8/1B6/PP3P2/4K3 b - - 0 1", "a7a6 e1e2 e8e7 e2d2", false,
         Motif::LaterPawnEndgame, kNone},
        {"king that comes in", "8/pp4k1/8/8/3K4/8/PP6/8 b - - 0 1", "g7g8 d4d5 g8f7 d5d6 f7f6 d6d7 f6f7 d7c7", false,
         Motif::KingInvades, "wKc7"},
        {"king that stays at home", "8/pp4k1/8/8/8/8/PP2K3/8 b - - 0 1", "g7g8 e2e3 g8f7 e3e4 f7f6 e4d3", false, Motif::KingInvades,
         kNone},
        {"two attacks that are evaded", "4k3/8/8/8/3q4/8/2P1PN2/R3K3 b - - 0 1", "e8d8 e2e3 d4d7 a1d1 d7d1 f2d1", false,
         Motif::GainedTime, kNone},
        {"queen that has to run", "4k3/8/8/3q4/8/8/2P1P3/R1N1K3 b - - 0 1", "e8e7 c2c4 d5c6 a1a6 c6c7", false, Motif::GainedTime,
         "wPc4 wRa6 c2c4"},
        {"pieces at home", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1",
         "h7h6 g1f3 a7a6 b1c3 h6h5 e2e3 a6a5 f1c4 h5h4", false, Motif::MoreDevelopment, ""},
        {"both sides develop", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1",
         "g8f6 g1f3 b8c6 b1c3 e7e6 e2e3 f8e7 f1e2 e8g8", false, Motif::MoreDevelopment, kNone},
    };
    for (const Case &row : cases)
        QTest::newRow(row.name) << QString(row.fen) << QString(row.line) << row.forPlayer << row.motif << QString(row.pieces);
}

void TestMotifs::consequences()
{
    QFETCH(QString, fen);
    QFETCH(QString, line);
    QFETCH(bool, forPlayer);
    QFETCH(Motif, motif);
    QFETCH(QString, pieces);
    const Position position = positionFromFen(fen.toStdString());
    const std::vector<Move> moves = movesFrom(position, line);
    const PlayedLine played(std::vector{position}, moves.front(), std::span(moves).subspan(1));
    const std::vector<Reason> reasons = consequencesOf(played, forPlayer ? played.player() : played.opponent());
    const auto reason = std::ranges::find(reasons, motif, &Reason::motif);
    QString text = kNone;
    if (reason != reasons.end()) {
        text = describe(*reason);
        if (reason->move)
            text += (reason->pieces.empty() && motif != Motif::LaterGain ? "" : " ") + QString::fromStdString(writeUci(reason->move->move));
    }
    QCOMPARE(text, pieces);
}

void TestMotifs::doubledPawns()
{
    const auto after = [](const char *fen, const char *line) {
        const Position position = positionFromFen(fen);
        const std::vector<Move> moves = movesFrom(position, line);
        return findDoubledPawns(PlayedLine(std::vector{position}, moves.front(), std::span(moves).subspan(1)));
    };
    constexpr const char *kFen = "4k3/pp3ppp/8/8/6b1/5N2/PP3PPP/4K3 w - - 0 1";
    const std::optional<Reason> doubled = after(kFen, "a2a3 g4f3 g2f3 e8d7");
    QVERIFY(doubled);
    QCOMPARE(describe(*doubled), "wPf2 wPf3");
    QCOMPARE(writeUci(doubled->move->move), "g2f3");
    QVERIFY(!after(kFen, "h2h3 g4f3 e1f1 e8d7")); // White does not take back.
    // The pawns were doubled before, only one of them is another one now.
    QVERIFY(!after("4k3/pp3ppp/8/8/5Pbr/5N2/PP3PPP/4K3 w - - 0 1", "a2a3 g4f3 g2f3 h4f4"));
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
    // 12. O-O-O: the pawn on b5 was taken before, so it is no part of what follows. Knight and bishop are an even trade.
    const std::vector<Reason> later = consequencesOf(lineOf(readAnalyzedGame("opera"), 23), Color::White);
    QCOMPARE(later.front().motif, Motif::LaterGain);
    QCOMPARE(later.front().material, (MaterialGain{.worth = 4, .rooks = -1, .queens = 1}));
    const auto gain = [](const char *fen, const char *line) {
        const Position position = positionFromFen(fen);
        const std::vector<Move> moves = movesFrom(position, line);
        return PlayedLine(std::vector{position}, moves.front(), std::span(moves).subspan(1)).gain();
    };
    using Gain = MaterialGain;
    QCOMPARE(gain("4k3/8/8/3p4/8/8/8/3RK3 w - - 0 1", "d1d5"), (Gain{.worth = 1, .pawns = 1}));
    QCOMPARE(gain("3rk3/8/8/3n4/8/8/8/3RK3 w - - 0 1", "d1d5"), Gain{}); // The rook is taken back.
    QCOMPARE(gain("4k3/8/2p5/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5 c6d5"), (Gain{.worth = 2, .bishops = -1, .rooks = 1}));
    QCOMPARE(gain("4k3/8/2p5/3r4/8/1B6/8/4K3 w - - 0 1", "b3d5"), Gain{.worth = 2}); // The reply is missing.
    QCOMPARE(gain("4k3/8/8/3q4/8/1B6/8/4K3 w - - 0 1", "b3d5"), (Gain{.worth = 9, .queens = 1}));
    QCOMPARE(gain("4k3/8/8/3n4/8/1B6/8/4K3 w - - 0 1", "b3d5"), (Gain{.worth = 3, .knights = 1}));
    // A bishop for a knight and a pawn: only the pawn counts.
    QCOMPARE(gain("4k3/8/4p3/3n4/8/1B6/8/3RK3 w - - 0 1", "b3d5 e6d5 d1d5 e8e7"), (Gain{.worth = 1, .pawns = 1}));
}

QTEST_GUILESS_MAIN(TestMotifs)
#include "tst_motifs.moc"
