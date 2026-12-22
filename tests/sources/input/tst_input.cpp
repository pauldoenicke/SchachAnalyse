// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/input.h"

#include <QTest>

using Kind = Input::Kind;

class TestInput : public QObject
{
    Q_OBJECT

private slots:
    void recognizes_data();
    void recognizes();
    void readsGameLinks_data();
    void readsGameLinks();
    void readsUsernames_data();
    void readsUsernames();
};

void TestInput::recognizes_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("kind");
    const auto add = [](const char *name, const QString &text, Kind kind) {
        QTest::newRow(name) << text << static_cast<int>(kind);
    };
    add("empty", "", Kind::Empty);
    add("blank", " \t\r\n ", Kind::Empty);

    add("PGN with headers", "[Event \"Test\"]\n[Result \"1-0\"]\n\n1. e4 e5 1-0", Kind::Pgn);
    add("PGN after a byte order mark", QString(QChar(QChar::ByteOrderMark)) + "[Event \"Test\"]\n\n1. e4 *", Kind::Pgn);
    add("PGN with a link in the header", "[Link \"https://www.chess.com/game/live/123\"]\n\n1. e4 *", Kind::Pgn);
    add("PGN with a link in a comment", "1. e4 {https://www.chess.com/game/live/123} e5 *", Kind::Pgn);
    add("PGN without headers", "1.e4 e5 2.Nf3", Kind::Pgn);
    add("PGN from a position", "12... Qxf2+ 13. Kh1", Kind::Pgn);
    add("moves after a word", "Final: 1. e4 e5", Kind::Pgn);
    add("PGN that begins with a comment", "{Final} 1. e4 e5", Kind::Pgn);
    add("moves without numbers", "e4 e5 Nf3 Nc6", Kind::Pgn);
    add("a single pawn move", "e4", Kind::Pgn);

    add("FEN", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1", Kind::Fen);
    add("only the pieces", "4k3/8/8/8/8/8/8/4K3", Kind::Fen);
    add("FEN with a missing rank", "4k3/8/8/8/8/8/4K3 w - - 0 1", Kind::Fen);

    add("link to another site", "https://lichess.org/abcdefgh", Kind::UnsupportedLink);
    add("link to another site without https", "lichess.org/abcdefgh", Kind::UnsupportedLink);
    add("name of another site ends like Chess.com", "https://www.notchess.com/game/live/123", Kind::UnsupportedLink);
    add("Chess.com is only part of the host", "https://chess.com.example.org/game/live/123", Kind::UnsupportedLink);
    add("Chess.com is only part of the path", "https://example.org/chess.com/game/live/123", Kind::UnsupportedLink);
    add("other page", "https://www.chess.com/puzzles", Kind::UnsupportedLink);
    add("game against the computer", "https://www.chess.com/game/computer/123", Kind::UnsupportedLink);
    add("number too long", "https://www.chess.com/game/live/1234567890123456789012", Kind::UnsupportedLink);

    add("sentence", "please find my game", Kind::Unknown);
    add("not a name", "müller", Kind::Unknown);
    add("too long for a name", QString(51, u'a'), Kind::Unknown);
    add("path traversal", "../../etc", Kind::Unknown);
    // Must not take long either.
    add("huge word", QString(5'000'000, u'a'), Kind::Unknown);
    add("many numbers", QString("1 ").repeated(1'000'000), Kind::Unknown);
    add("many dots", QString("a.").repeated(1'000'000), Kind::Unknown);
}

void TestInput::recognizes()
{
    QFETCH(QString, text);
    QTEST(static_cast<int>(readInput(text).kind), "kind");
}

void TestInput::readsGameLinks_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("daily");
    QTest::addColumn<QString>("id");
    QTest::addColumn<QString>("username");
    const QString uuid = "00000000-0000-11ee-8000-00000000000a";
    QTest::newRow("live") << "https://www.chess.com/game/live/123456" << false << "123456" << "";
    QTest::newRow("without https") << "chess.com/game/live/123456" << false << "123456" << "";
    QTest::newRow("http") << "http://www.chess.com/game/live/123456" << false << "123456" << "";
    QTest::newRow("mobile host") << "https://m.chess.com/game/live/123456/" << false << "123456" << "";
    QTest::newRow("parameters") << "https://www.chess.com/game/live/123456?username=Some_Name&move=12" << false << "123456"
                                << "Some_Name";
    QTest::newRow("useless name") << "https://www.chess.com/game/live/123456?username=a%2Fb" << false << "123456" << "";
    QTest::newRow("fragment") << "https://www.chess.com/game/live/123456#5" << false << "123456" << "";
    QTest::newRow("analysis") << "https://www.chess.com/analysis/game/live/123456?tab=review" << false << "123456" << "";
    QTest::newRow("analysis with a tab") << "https://www.chess.com/analysis/game/live/123456/review" << false << "123456" << "";
    QTest::newRow("language") << "https://www.chess.com/de/game/live/123456" << false << "123456" << "";
    QTest::newRow("app") << "https://www.chess.com/live/game/123456" << false << "123456" << "";
    QTest::newRow("without a kind") << "https://www.chess.com/game/123456" << false << "123456" << "";
    QTest::newRow("old") << "https://www.chess.com/live#g=123456" << false << "123456" << "";
    QTest::newRow("daily") << "https://www.chess.com/game/daily/123456" << true << "123456" << "";
    QTest::newRow("daily from the app") << "https://www.chess.com/daily/game/123456" << true << "123456" << "";
    QTest::newRow("UUID") << "https://www.chess.com/game/live/" + uuid.toUpper() << false << uuid << "";
    QTest::newRow("shared by the app") << "Check out this #chess game: a vs b - https://www.chess.com/live/game/123456."
                                       << false << "123456" << "";
    QTest::newRow("after a numbered word") << "Runde 3. bester Zug https://www.chess.com/game/live/123456" << false << "123456" << "";
    QTest::newRow("after a numbered move") << "Look at 3. Bb5: https://www.chess.com/game/live/123456" << false << "123456" << "";
    QTest::newRow("in parentheses") << "(see https://www.chess.com/game/live/123456)" << false << "123456" << "";
    QTest::newRow("only the number") << "123456789012" << false << "123456789012" << "";
}

void TestInput::readsGameLinks()
{
    QFETCH(QString, text);
    QFETCH(bool, daily);
    const Input input = readInput(text);
    QCOMPARE(static_cast<int>(input.kind), static_cast<int>(Kind::GameLink));
    QCOMPARE(input.link.kind == GameLink::Kind::Daily, daily);
    QTEST(input.link.id, "id");
    QTEST(input.link.username, "username");
}

void TestInput::readsUsernames_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("username");
    QTest::newRow("plain") << " Some_Name-1\n" << "Some_Name-1";
    QTest::newRow("with @") << "@Some_Name" << "Some_Name";
    QTest::newRow("only digits") << "2024" << "2024";
    QTest::newRow("many digits with @") << "@123456789012" << "123456789012";
    QTest::newRow("like a move") << "Nf3" << "Nf3";
    QTest::newRow("profile") << "https://www.chess.com/member/some_name" << "some_name";
    QTest::newRow("archive") << "https://www.chess.com/games/archive/some_name?gameType=live" << "some_name";
    QTest::newRow("API") << "https://api.chess.com/pub/player/some_name/games/2020/05" << "some_name";
}

void TestInput::readsUsernames()
{
    QFETCH(QString, text);
    const Input input = readInput(text);
    QCOMPARE(static_cast<int>(input.kind), static_cast<int>(Kind::Username));
    QTEST(input.username, "username");
}

QTEST_APPLESS_MAIN(TestInput)
#include "tst_input.moc"
