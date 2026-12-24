// SPDX-License-Identifier: GPL-3.0-or-later
// Explains every move of many random games. A small search on material replaces the engine. What the coach claims
// about attacks and material is checked again with PlainBoard.
#include "plain_board.h"

#include "core/coach/explanation.h"
#include "core/coach/game_summary.h"
#include "core/notation/fen.h"

#include <QTest>

#include <algorithm>
#include <map>
#include <random>
#include <string>

using namespace core;

namespace {

constexpr int kGames = 60;
constexpr int kMaxPlies = 90;
constexpr int kLineLength = 8;
constexpr int kEndgames = 12000;

int balanceFor(const Position &position, Color player)
{
    const int white = PlainBoard(position).material();
    return player == Color::White ? white : -white;
}

struct Choice
{
    Move move;
    int balance; // for the player after the best capture in reply
    bool mates = false;
};

// Looks at every move and every reply.
std::optional<Choice> choose(const Position &position)
{
    std::optional<Choice> best;
    for (const Move &move : position.legalMoves()) {
        const Position after = *position.after(move);
        const std::vector<Move> replies = after.legalMoves();
        if (replies.empty() && after.inCheck())
            return Choice{move, 1000, true};
        const PlainBoard board(after);
        int worst = 0;
        for (const Move &reply : replies)
            worst = std::max(worst, PlainBoard::worth(board.at(reply.to)));
        // Stalemate is worth nothing, however much is captured.
        const int balance = replies.empty() ? 0 : balanceFor(after, position.sideToMove()) - worst;
        if (!best || balance > best->balance)
            best = Choice{move, balance};
    }
    return best;
}

Evaluation evaluate(const Position &start)
{
    const Color player = start.sideToMove();
    Evaluation evaluation{Centipawns{0}, {}, std::nullopt};
    Position position = start;
    for (int ply = 0; ply < kLineLength; ++ply) {
        const std::optional<Choice> choice = choose(position);
        if (!choice)
            break;
        if (ply == 0 && choice->mates)
            evaluation.score = Mate{1, player};
        else if (ply == 0) {
            const int value = 100 * choice->balance;
            evaluation.score = Centipawns{player == Color::White ? value : -value};
        }
        evaluation.line.push_back(choice->move);
        position = *position.after(choice->move);
    }
    evaluation.alternative = evaluation.score;
    return evaluation;
}

struct Claim
{
    Reason reason;
    Position before;
    Move move;
    std::vector<Move> continuation;
    std::optional<Position> earlier; // before the last move of the opponent
};

// Balance of the player after so many moves of the continuation, minus the balance before the move
int gainAfter(const Claim &claim, std::size_t plies)
{
    Position position = *claim.before.after(claim.move);
    for (std::size_t index = 0; index < std::min(plies, claim.continuation.size()); ++index)
        position = *position.after(claim.continuation[index]);
    return balanceFor(position, claim.reason.player) - balanceFor(claim.before, claim.reason.player);
}

QString problemWith(const Claim &claim)
{
    const Reason &reason = claim.reason;
    const std::vector<PlacedPiece> &pieces = reason.pieces;
    const Position after = *claim.before.after(claim.move);
    const PlainBoard board(after);
    const bool white = reason.player == Color::White;
    if (reason.material.worth > 0) {
        // Won back from the opponent's last move does not count as won.
        const int lost = claim.earlier ? balanceFor(*claim.earlier, reason.player) - balanceFor(claim.before, reason.player) : 0;
        bool wins = false;
        for (std::size_t plies = 0; plies <= claim.continuation.size(); ++plies)
            wins |= gainAfter(claim, plies) >= reason.material.worth && gainAfter(claim, plies) > lost;
        if (!wins || gainAfter(claim, claim.continuation.size()) <= 0)
            return "does not win that much";
    }
    switch (reason.motif) {
    case Motif::Fork: {
        if (!board.attacks(pieces[0].square, pieces[1].square) || !board.attacks(pieces[0].square, pieces[2].square))
            return "attacks only one target";
        const auto takes = [&](std::size_t index) {
            return index < claim.continuation.size() && claim.continuation[index].from == pieces[0].square
                && claim.continuation[index].to == pieces[1].square;
        };
        if (!takes(1) && !takes(3))
            return "does not capture the target";
        // The opponent takes back, and maybe the player once more.
        const std::size_t capture = takes(1) ? 1 : 3;
        return gainAfter(claim, capture + 1) > 0 || gainAfter(claim, capture + 3) > 0 ? "" : "wins nothing";
    }
    case Motif::Pin:
        if (!board.attacks(pieces[0].square, pieces[1].square) || board.attacks(pieces[0].square, pieces[2].square)
            || !board.without(pieces[1].square).attacks(pieces[0].square, pieces[2].square))
            return "not on one line";
        return PlainBoard::worth(board.at(pieces[2].square)) > PlainBoard::worth(board.at(pieces[1].square))
            ? "" : "nothing valuable behind";
    case Motif::CapturedLoosePiece:
        return board.canTake(!white, claim.move.to) ? "can be taken back" : "";
    case Motif::Threat:
    case Motif::DoubleThreat:
        for (std::size_t target = 1; target < pieces.size(); ++target) {
            if (!board.attacks(pieces[0].square, pieces[target].square))
                return "does not attack";
            if (board.exchange(pieces[0].square.index, pieces[target].square.index) <= 0)
                return "wins nothing there";
        }
        return "";
    case Motif::DiscoveredAttack:
        return board.attacks(pieces[1].square, pieces[2].square)
                && !PlainBoard(claim.before).attacks(pieces[1].square, pieces[2].square) ? "" : "is no discovery";
    case Motif::Skewer:
        return board.attacks(pieces[0].square, pieces[1].square)
                && board.without(pieces[1].square).attacks(pieces[0].square, pieces[2].square) ? "" : "not on one line";
    case Motif::RemovedDefender:
        return PlainBoard(claim.before).attacks(pieces[0].square, pieces[1].square) ? "" : "protected nothing";
    case Motif::Checkmate:
    case Motif::BackRankMate:
        return after.inCheck() && after.legalMoves().empty() ? "" : "no mate";
    case Motif::Interference:
        return PlainBoard(claim.before).attacks(pieces[1].square, pieces[2].square)
                && !board.attacks(pieces[1].square, pieces[2].square) ? "" : "still protected";
    default:
        return "";
    }
}

// Checks everything that the explanation says. line: how the engine goes on after the move
QString firstProblem(const MoveExplanation &explanation, const std::vector<Move> &line, const std::optional<Position> &earlier,
                     std::map<Motif, int> &seen)
{
    const MoveInPosition &played = explanation.played;
    std::vector<Claim> claims;
    for (const Reason &reason : explanation.reasons)
        claims.push_back({reason, played.position, played.move, line, earlier});
    const auto add = [&](const std::optional<Alternative> &other, const std::optional<Position> &before) {
        if (other)
            claims.push_back({other->reason, other->first.position, other->first.move, other->continuation, before});
    };
    add(explanation.better, earlier);
    add(explanation.punishment, played.position);
    if (explanation.next)
        add(explanation.next->move, explanation.next->reply ? explanation.next->reply->position : played.position);
    for (const Claim &claim : claims) {
        ++seen[claim.reason.motif];
        const QString problem = problemWith(claim);
        if (!problem.isEmpty()) {
            return QStringLiteral("Motif %1 %2: %3").arg(static_cast<int>(claim.reason.motif))
                .arg(problem, QString::fromStdString(claim.before.fen()));
        }
    }
    return {};
}

// Both kings and a few other pieces, one king close to the edge. Empty if such a position is impossible.
// bare: the king in the corner has a single piece left, and the other side only pawns.
std::optional<Position> randomEndgame(std::mt19937 &random, bool bare)
{
    std::string board(64, '.');
    const auto place = [&](char piece, int rank) {
        const std::size_t square = 8 * rank + random() % 8;
        if (board[square] == '.')
            board[square] = piece;
    };
    if (bare) {
        board[7] = 'k';
        board[8 * (1 + random() % 2) + 5] = 'K';
        board[8 * (random() % 3) + 6] = "nbr"[random() % 3];
        for (unsigned count = 2 + random() % 4; count > 0; --count)
            place(random() % 4 > 0 ? 'P' : 'p', 1 + random() % 6);
    } else {
        place('k', random() % 2);
        place('K', random() % 4);
        constexpr std::string_view kPieces = "QRBNPPPnbrppp";
        for (unsigned count = 1 + random() % 4; count > 0; --count) {
            const char piece = kPieces[random() % kPieces.size()];
            place(piece, piece == 'P' || piece == 'p' ? 1 + random() % 6 : random() % 8);
        }
    }
    std::string fen;
    for (std::size_t square = 0; square < 64; ++square) {
        if (square > 0 && square % 8 == 0)
            fen += '/';
        fen += board[square] == '.' ? '1' : board[square];
    }
    return readFen(fen + (random() % 4 > 0 ? " w - - 0 40" : " b - - 0 40")).position;
}

} // namespace

class TestRandomGames : public QObject
{
    Q_OBJECT

private slots:
    void claimsAreTrue();
    void lastMoves();
};

void TestRandomGames::claimsAreTrue()
{
    std::mt19937 random(20261223);
    std::map<Motif, int> seen;
    for (int number = 0; number < kGames; ++number) {
        Game game;
        while (game.mainLine().size() <= kMaxPlies) {
            const Position &position = game.node(game.mainLine().back()).position;
            const std::vector<Move> moves = position.legalMoves();
            if (moves.empty())
                break;
            // Half of the moves are sensible, otherwise tactics would hardly ever work.
            const Move move = random() % 2 == 0 ? choose(position)->move : moves[random() % moves.size()];
            if (!game.play(move))
                break;
        }
        game.setResult(Result::Draw);

        std::vector<std::optional<Evaluation>> evaluations;
        for (const Game::NodeId id : game.mainLine()) {
            const std::optional<Evaluation> end = evaluationAtEnd(game, id);
            evaluations.push_back(end ? *end : evaluate(game.node(id).position));
        }
        QVERIFY(summarize(game, evaluations));

        for (std::size_t ply = 1; ply < game.mainLine().size(); ++ply) {
            const std::optional<MoveExplanation> explanation = explainMove(game, ply, evaluations);
            QVERIFY(explanation);
            std::optional<Position> earlier;
            if (ply > 1)
                earlier = game.node(game.mainLine()[ply - 2]).position;
            const QString problem = firstProblem(*explanation, evaluations[ply]->line, earlier, seen);
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
        }
    }
    // Otherwise the test would prove nothing.
    for (const Motif motif : {Motif::Fork, Motif::Pin, Motif::CapturedLoosePiece, Motif::Threat, Motif::DoubleThreat}) {
        QVERIFY2(seen[motif] >= 10, qPrintable(QStringLiteral("Motif %1 occurs %2 times")
                                                   .arg(static_cast<int>(motif)).arg(seen[motif])));
    }
    qInfo("%d forks, %d pins, %d loose pieces, %d threats", seen[Motif::Fork], seen[Motif::Pin],
          seen[Motif::CapturedLoosePiece], seen[Motif::Threat] + seen[Motif::DoubleThreat]);
}

// The end of the game leaves the engine no line, and a forced reply hardly any choice. Every line may also be cut off.
void TestRandomGames::lastMoves()
{
    std::mt19937 random(20261224);
    std::map<Motif, int> seen;
    std::map<Ending, int> endings;
    int thrownAway = 0; // a weak move captures and ends the game with stalemate
    int forced = 0;
    for (int number = 0; number < kEndgames; ++number) {
        const std::optional<Position> start = randomEndgame(random, number % 2 == 0);
        if (!start || Game(*start).endingAt(Game::kStart) != Ending::None)
            continue;
        std::optional<Evaluation> before;
        for (const Move &move : start->legalMoves()) {
            Game game(*start);
            const std::optional<Game::NodeId> id = game.play(move);
            QVERIFY(id);
            const Ending ending = game.endingAt(*id);
            const Position after = game.node(*id).position;
            if (ending == Ending::None && after.legalMoves().size() > 1)
                continue;
            ++endings[ending];
            forced += ending == Ending::None;
            game.setResult(Result::Draw);
            if (!before)
                before = evaluate(*start);
            const std::optional<Evaluation> end = evaluationAtEnd(game, *id);
            const Evaluation known = end ? *end : evaluate(after);
            for (std::size_t length = 0; length <= known.line.size(); ++length) {
                Evaluation shortened = known;
                shortened.line.resize(length);
                Evaluation best = *before;
                best.line.resize(std::min(best.line.size(), length + 1));
                const std::vector<std::optional<Evaluation>> evaluations{best, shortened};
                const std::optional<MoveExplanation> explanation = explainMove(game, 1, evaluations);
                QVERIFY(explanation);
                thrownAway += ending == Ending::Stalemate && isWeak(explanation->moveClass) && start->pieceAt(move.to).has_value();
                QVERIFY(summarize(game, evaluations));
                const QString problem = firstProblem(*explanation, shortened.line, std::nullopt, seen);
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
            }
        }
    }
    for (const Ending ending : {Ending::Checkmate, Ending::Stalemate, Ending::InsufficientMaterial})
        QVERIFY2(endings[ending] >= 50, qPrintable(QString::number(endings[ending])));
    QVERIFY2(thrownAway >= 50 && forced >= 50, qPrintable(QStringLiteral("%1 %2").arg(thrownAway).arg(forced)));
}

QTEST_GUILESS_MAIN(TestRandomGames)
#include "tst_random_games.moc"
