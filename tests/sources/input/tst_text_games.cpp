// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/text_games.h"

#include <QTest>

using Code = SourceError::Code;

class TestTextGames : public QObject
{
    Q_OBJECT

private slots:
    void readsPgn();
    void reportsUnreadableGames();
    void refusesRunningGames_data();
    void refusesRunningGames();
    void leavesOutRunningGames();
    void acceptsOpenGamesFromElsewhere();
    void readsFen();
    void reportsFenError();
};

void TestTextGames::readsPgn()
{
    const LoadResult result = readPgnText("[White \"Müller\"]\n[Result \"1-0\"]\n\n1. e4 e5 1-0\n\n[White \"B\"]\n\n1. d4 *");
    QVERIFY(!result.error);
    QCOMPARE(result.games.size(), 2);
    QCOMPARE(result.games[0].game.header("White"), std::string_view("Müller"));
    QVERIFY(result.games[0].game.isFinished());
    QVERIFY(!result.games[0].summary);
}

void TestTextGames::reportsUnreadableGames()
{
    LoadResult result = readPgnText("1. e4 Ke7 1-0");
    QVERIFY(result.error);
    QCOMPARE(result.error->code, Code::InvalidPgn);
    QCOMPARE(result.error->pgnIssues.size(), std::size_t(1));

    result = readPgnText("1. e4 Ke7 1-0\n\n[White \"B\"]\n\n1. d4 d5 1-0");
    QVERIFY(!result.error);
    QCOMPARE(result.games.size(), 1);
    QCOMPARE(result.issues.size(), std::size_t(1));
}

void TestTextGames::refusesRunningGames_data()
{
    QTest::addColumn<QString>("pgn");
    QTest::newRow("site") << "[Site \"Chess.com\"]\n[Result \"*\"]\n\n1. e4 e5 *";
    QTest::newRow("link") << "[Link \"https://www.chess.com/game/live/123\"]\n\n1. e4 e5 *";
    QTest::newRow("without a result") << "[Site \"Chess.com\"]\n\n1. e4 e5";
    QTest::newRow("only the header claims a result") << "[Site \"Chess.com\"]\n[Result \"1-0\"]\n\n1. e4 e5 *";
    QTest::newRow("only the end claims a result") << "[Site \"Chess.com\"]\n[Result \"*\"]\n\n1. e4 e5 1-0";
    QTest::newRow("position") << "[Site \"CHESS.COM\"]\n[SetUp \"1\"]\n[FEN \"4k3/8/8/8/8/8/4P3/4K3 w - - 0 1\"]\n\n*";
}

void TestTextGames::refusesRunningGames()
{
    QFETCH(QString, pgn);
    const LoadResult result = readPgnText(pgn);
    QVERIFY(result.games.isEmpty());
    QVERIFY(result.error);
    QCOMPARE(result.error->code, Code::GameNotFinished);
}

void TestTextGames::leavesOutRunningGames()
{
    const LoadResult result = readPgnText("[Site \"Chess.com\"]\n\n1. e4 *\n\n[Site \"Chess.com\"]\n\n1. d4 d5 1-0");
    QVERIFY(!result.error);
    QCOMPARE(result.games.size(), 1);
    QCOMPARE(result.runningGames, 1);
}

void TestTextGames::acceptsOpenGamesFromElsewhere()
{
    const LoadResult result = readPgnText("[Site \"Club\"]\n\n1. e4 e5 *");
    QCOMPARE(result.games.size(), 1);
    QVERIFY(!result.games[0].game.isFinished());
}

void TestTextGames::readsFen()
{
    const std::string fen = "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1";
    const LoadResult result = readFenText(QString::fromStdString(fen));
    QCOMPARE(result.games.size(), 1);
    const core::Game &game = result.games[0].game;
    QCOMPARE(game.node(core::Game::kStart).position.fen(), fen);
    QVERIFY(!game.isFinished());
}

void TestTextGames::reportsFenError()
{
    const LoadResult result = readFenText("4k3/8/8/8/8/8/8/8 w - - 0 1");
    QVERIFY(result.error);
    QCOMPARE(result.error->code, Code::InvalidFen);
    QCOMPARE(static_cast<int>(result.error->fenError), static_cast<int>(core::FenError::MissingKing));
}

QTEST_APPLESS_MAIN(TestTextGames)
#include "tst_text_games.moc"
