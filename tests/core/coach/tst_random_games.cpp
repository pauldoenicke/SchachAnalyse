// SPDX-License-Identifier: GPL-3.0-or-later
// Explains every move of many random games. A small search on material replaces the engine. What the coach claims
// about attacks and material is checked again with PlainBoard.
#include "plain_board.h"

#include "core/coach/explanation.h"
#include "core/coach/game_summary.h"

#include <QTest>

#include <algorithm>
#include <map>
#include <random>

using namespace core;

namespace {

constexpr int kGames = 60;
constexpr int kMaxPlies = 90;
constexpr int kLineLength = 8;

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
        const int balance = balanceFor(after, position.sideToMove()) - worst;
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

} // namespace

class TestRandomGames : public QObject
{
    Q_OBJECT

private slots:
    void claimsAreTrue();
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
            std::vector<Claim> claims;
            std::optional<Position> earlier;
            if (ply > 1)
                earlier = game.node(game.mainLine()[ply - 2]).position;
            for (const Reason &reason : explanation->reasons) {
                claims.push_back({reason, explanation->played.position, explanation->played.move,
                                  evaluations[ply]->line, earlier});
            }
            const auto add = [&](const std::optional<Alternative> &other, const std::optional<Position> &before) {
                if (other)
                    claims.push_back({other->reason, other->first.position, other->first.move, other->continuation, before});
            };
            add(explanation->better, earlier);
            add(explanation->punishment, explanation->played.position);
            if (explanation->next) {
                const std::optional<MoveInPosition> &reply = explanation->next->reply;
                add(explanation->next->move, reply ? reply->position : explanation->played.position);
            }
            for (const Claim &claim : claims) {
                ++seen[claim.reason.motif];
                const QString problem = problemWith(claim);
                QVERIFY2(problem.isEmpty(), qPrintable(QStringLiteral("Motif %1 %2: %3")
                                                           .arg(static_cast<int>(claim.reason.motif))
                                                           .arg(problem, QString::fromStdString(claim.before.fen()))));
            }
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

QTEST_GUILESS_MAIN(TestRandomGames)
#include "tst_random_games.moc"
