// SPDX-License-Identifier: GPL-3.0-or-later
#include "../same_game.h"

#include "core/notation/fen.h"
#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "core/notation/san.h"

#include <QTest>

#include <random>

using namespace core;

// Damages valid texts at random, but in the same way on every run.
class TestRandom : public QObject
{
    Q_OBJECT

private slots:
    void fen();
    void pgn();
    void playedGames();
};

static std::size_t below(std::mt19937 &random, std::size_t limit)
{
    // The values of uniform_int_distribution depend on the standard library.
    return random() % limit;
}

static std::string damaged(std::string text, std::string_view alphabet, std::mt19937 &random)
{
    for (std::size_t changes = 1 + below(random, 3); changes > 0 && !text.empty(); --changes) {
        const std::size_t at = below(random, text.size());
        const std::size_t length = 1 + below(random, 8);
        switch (below(random, 5)) {
        case 0:
            text[at] = alphabet[below(random, alphabet.size())];
            break;
        case 1:
            text.insert(at, 1, alphabet[below(random, alphabet.size())]);
            break;
        case 2:
            text.erase(at, length);
            break;
        case 3:
            text.insert(below(random, text.size()), text.substr(at, length));
            break;
        default:
            text[at] = static_cast<char>(random() & 0xFF);
            break;
        }
    }
    return text;
}

void TestRandom::fen()
{
    const std::string samples[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1",
        "rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3",
        "r3k2r/8/3Q4/8/8/5q2/8/R3K2R b KQkq - 0 1",
    };
    std::mt19937 random(20261222);
    int accepted = 0;
    for (int i = 0; i < 100'000; ++i) {
        const std::string text = damaged(samples[below(random, std::size(samples))], "/pPnNbBrRqQkK12345678 wb-KQkqabcdefgh", random);
        const FenResult result = readFen(text);
        QCOMPARE(result.position.has_value(), result.error == FenError::None);
        if (!result.position)
            continue;
        ++accepted;
        const std::string fen = result.position->fen();
        QCOMPARE(readFen(fen).position->fen(), fen);
        for (const Move &move : result.position->legalMoves()) {
            // Every move must lead to a valid position as well, otherwise the king could be captured.
            const std::string next = result.position->after(move)->fen();
            const FenResult again = readFen(next);
            QVERIFY2(again.position && again.position->fen() == next, qPrintable(QString::fromStdString(fen + " | " + next)));
        }
    }
    QVERIFY(accepted > 1000);
}

void TestRandom::pgn()
{
    const std::string sample = R"([Event "Test \"A\""]
[White "Anna"]
[Result "1-0"]

{ Start } 1. e4 $1 { [%clk 0:03:00.5] gut } 1... e5 (1... c5 2. Nf3 (2. c3 d5) 2... d6!?) 2. Nf3 Nc6 ; Zeile
(2... d6 {ruhig}) 3. Bb5 a6 (3... a6 4. Bxc6) 4. O-O? 1-0

[Event "B"]
[SetUp "1"]
[FEN "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 10 20"]
[Result "*"]

20... 0-0-0 21. Kf2 Rdf8+ (21... Rhf8+ {[%clk 1:00:00]}) *
)";
    std::mt19937 random(20261222);
    std::size_t games = 0;
    std::size_t issues = 0;
    for (int i = 0; i < 30'000; ++i) {
        const std::string text = damaged(sample, "()[]{};$%*\"\\!?.- \n0123456789abcdefghNBRQKO", random);
        const PgnContent content = readPgn(text);
        games += content.games.size();
        issues += content.issues.size();
        const std::string written = writePgn(content.games);
        const PgnContent again = readPgn(written);
        QVERIFY2(again.issues.empty() && again.games.size() == content.games.size(), text.c_str());
        for (std::size_t n = 0; n < content.games.size(); ++n) {
            const QString difference = differenceBetween(content.games[n], again.games[n]);
            QVERIFY2(difference.isEmpty(), qPrintable(difference + '\n' + QString::fromStdString(text) + '\n' + QString::fromStdString(written)));
        }
    }
    QVERIFY(games > 10'000);
    QVERIFY(issues > 10'000);
}

void TestRandom::playedGames()
{
    std::mt19937 random(20261222);
    for (int i = 0; i < 100; ++i) {
        Game game;
        for (int ply = 0; ply < 300; ++ply) {
            const Position position = game.node(game.mainLine().back()).position;
            const std::vector<Move> moves = position.legalMoves();
            if (moves.empty())
                break;
            // Every legal move must be unambiguous in algebraic notation.
            for (const Move &move : moves)
                QVERIFY(readSan(position, writeSan(position, move)).move == move);
            game.record(moves[below(random, moves.size())]);
            const auto anywhere = static_cast<Game::NodeId>(below(random, game.mainLine().size()));
            const std::vector<Move> others = game.node(anywhere).position.legalMoves();
            if (!others.empty())
                game.explore(anywhere, others[below(random, others.size())]);
        }
        const PgnContent content = readPgn(writePgn(game));
        QVERIFY(content.issues.empty());
        QCOMPARE(differenceBetween(game, content.games.at(0)), QString());
    }
}

QTEST_APPLESS_MAIN(TestRandom)
#include "tst_random.moc"
