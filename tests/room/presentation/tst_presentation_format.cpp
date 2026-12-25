// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_reader.h"
#include "room/presentation/presentation_rules.h"
#include "room/presentation/presented_game.h"
#include "room/protocol/json_format.h"

#include <QTest>

using namespace room;

namespace {

core::Game gameOf(const char *pgn)
{
    return core::readPgn(pgn).games.front();
}

const char *kFoolsMate = "[White \"Anna\"]\n[Black \"Ben\"]\n[Date \"2026.12.25\"]\n\n1. f3 e5 2. g4 Qh4# 0-1\n";

} // namespace

// Messages of a presentation, what fits a game, the presented game, and the rules of the host.
class TestPresentationFormat : public QObject
{
    Q_OBJECT

private slots:
    void writesAndReadsEverything();
    void refusesPlayerMessages_data();
    void refusesPlayerMessages();
    void refusesHostMessages_data();
    void refusesHostMessages();
    void largestMessagesFit();
    void viewsThatFit();
    void evaluationsThatFit();
    void presentedGame();
    void informationIsPlainText();
    void refusesPresentedGames_data();
    void refusesPresentedGames();
    void rulesDecideWhoLeads();
};

void TestPresentationFormat::writesAndReadsEverything()
{
    const SharedView view{3, {"e2e4", "e7e5"}, {{0, 0, 7}, {63, 63, 1}}, {{1, 18, 2}}};
    const SharedEvaluation evaluation{2, {"a2a3"}, false, 31, {{{true, 3, true}, {"d1h5"}}, {{false, -120}, {}}}};
    const std::vector<PlayerMessage> fromPlayers{StartPresentation{}, TakeControl{7}, HandOver{8}, EndPresentation{},
                                                 ShowView{view}, ShareEvaluations{{evaluation, evaluation}},
                                                 SetPaused{true}};
    for (const PlayerMessage &message : fromPlayers) {
        const std::optional<PlayerMessage> read = readPlayerMessage(writePlayerMessage(message));
        QVERIFY(read);
        QCOMPARE(read->index(), message.index());
        QCOMPARE(writePlayerMessage(*read), writePlayerMessage(message));
    }
    QVERIFY(std::get<ShowView>(*readPlayerMessage(writePlayerMessage(ShowView{view}))).view == view);
    QVERIFY(std::get<ShareEvaluations>(*readPlayerMessage(writePlayerMessage(ShareEvaluations{{evaluation}}))).evaluations
            == std::vector{evaluation});

    const PresentationState state{true, 1, 0, 12, 3, 1};
    const std::vector<HostMessage> fromHost{state, PresentedGame{"1. e4 *"}, ShowView{view},
                                            ShareEvaluations{{evaluation}}, SetPaused{false}};
    for (const HostMessage &message : fromHost) {
        const std::optional<HostMessage> read = readHostMessage(writeHostMessage(message));
        QVERIFY(read);
        QCOMPARE(writeHostMessage(*read), writeHostMessage(message));
    }
    QVERIFY(std::get<PresentationState>(*readHostMessage(writeHostMessage(state))) == state);

    const Greeting greeting{kProtocolVersion, std::nullopt, false, PresentationInfo{"Anna", "Ben", "0-1", "2026.12.25"}};
    QVERIFY(std::get<Greeting>(*readHostMessage(writeHostMessage(greeting))) == greeting);
}

void TestPresentationFormat::refusesPlayerMessages_data()
{
    QTest::addColumn<QByteArray>("bytes");
    const auto view = [](const char *content) { return QByteArray(R"({"type":"view","view":)") + content + "}"; };
    const auto evaluation = [](const char *content) {
        return QByteArray(R"({"type":"evaluations","evaluations":[)") + content + "]}";
    };
    QTest::newRow("negative epoch") << QByteArray(R"({"type":"takeControl","epoch":-1})");
    QTest::newRow("no epoch") << QByteArray(R"({"type":"handOver"})");
    QTest::newRow("paused as text") << QByteArray(R"({"type":"paused","paused":"yes"})");
    QTest::newRow("start with more") << QByteArray(R"({"type":"startPresentation","seat":1})");
    QTest::newRow("negative ply") << view(R"({"ply":-1,"line":[],"squares":[],"arrows":[]})");
    QTest::newRow("broken ply") << view(R"({"ply":1.5,"line":[],"squares":[],"arrows":[]})");
    QTest::newRow("huge ply") << view(R"({"ply":18001,"line":[],"squares":[],"arrows":[]})");
    QTest::newRow("number as move") << view(R"({"ply":0,"line":[1],"squares":[],"arrows":[]})");
    QTest::newRow("long move") << view(R"({"ply":0,"line":["e2e4e5"],"squares":[],"arrows":[]})");
    QTest::newRow("square off the board") << view(R"({"ply":0,"line":[],"squares":[[64,64,0]],"arrows":[]})");
    QTest::newRow("unknown color") << view(R"({"ply":0,"line":[],"squares":[],"arrows":[[1,2,8]]})");
    QTest::newRow("half an arrow") << view(R"({"ply":0,"line":[],"squares":[],"arrows":[[1,2]]})");
    QTest::newRow("no marks") << view(R"({"ply":0,"line":[]})");
    QTest::newRow("unknown field") << view(R"({"ply":0,"line":[],"squares":[],"arrows":[],"flipped":true})");
    QByteArray longLine = R"({"ply":0,"line":[)";
    for (int i = 0; i <= kLongestSharedLine; ++i)
        longLine += i == 0 ? R"("e2e4")" : R"(,"e2e4")";
    QTest::newRow("long line") << view(longLine + R"(],"squares":[],"arrows":[]})");
    QByteArray manyMarks = R"({"ply":0,"line":[],"squares":[)";
    for (int i = 0; i <= kMostMarks; ++i)
        manyMarks += i == 0 ? "[0,0,0]" : ",[0,0,0]";
    QTest::newRow("many marks") << view(manyMarks + R"(],"arrows":[]})");
    QTest::newRow("no evaluations") << evaluation("");
    QTest::newRow("no variations")
        << evaluation(R"({"ply":0,"line":[],"game":true,"depth":1,"variations":[]})");
    QTest::newRow("mate in minus one")
        << evaluation(R"({"ply":0,"line":[],"game":true,"depth":1,"variations":[{"score":{"value":-1,"mate":"white"},"moves":[]}]})");
    QTest::newRow("huge score")
        << evaluation(R"({"ply":0,"line":[],"game":true,"depth":1,"variations":[{"score":{"value":100001},"moves":[]}]})");
    QTest::newRow("deep search")
        << evaluation(R"({"ply":0,"line":[],"game":true,"depth":1001,"variations":[{"score":{"value":0},"moves":[]}]})");
    QTest::newRow("game as text")
        << evaluation(R"({"ply":0,"line":[],"game":"yes","depth":1,"variations":[{"score":{"value":0},"moves":[]}]})");
    QByteArray many;
    for (int i = 0; i <= kMostEvaluationsPerMessage; ++i)
        many += QByteArray(i == 0 ? "" : ",") + R"({"ply":0,"line":[],"game":true,"depth":1,"variations":[{"score":{"value":0},"moves":[]}]})";
    QTest::newRow("too many evaluations") << evaluation(many);
}

void TestPresentationFormat::refusesPlayerMessages()
{
    QFETCH(QByteArray, bytes);
    QVERIFY(!readPlayerMessage(bytes));
}

void TestPresentationFormat::refusesHostMessages_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("third seat leads")
        << QByteArray(R"({"type":"presentation","active":true,"leader":2,"source":0,"epoch":1,"audience":0})");
    QTest::newRow("no audience") << QByteArray(R"({"type":"presentation","active":true,"leader":0,"source":0,"epoch":1})");
    QTest::newRow("ended by nobody")
        << QByteArray(R"({"type":"presentation","active":false,"leader":0,"source":0,"epoch":1,"audience":0,"endedBy":-1})");
    QTest::newRow("game as number") << QByteArray(R"({"type":"presentedGame","pgn":5})");
    QTest::newRow("huge game")
        << QByteArray(R"({"type":"presentedGame","pgn":")") + QByteArray(kLongestPresentedGame + 1, 'a') + "\"}";
    const QByteArray greeting = R"({"type":"greeting","version":2,"checks":false,"presentation":)";
    QTest::newRow("unknown result") << greeting + R"({"white":"A","black":"B","result":"2-0","date":""}})";
    QTest::newRow("invisible name") << greeting + "{\"white\":\"\\u202e\",\"black\":\"B\",\"result\":\"1-0\",\"date\":\"\"}}";
    QTest::newRow("long name") << greeting + R"({"white":")" + QByteArray(kLongestGameInfo + 1, 'a')
            + R"(","black":"B","result":"1-0","date":""}})";
    QTest::newRow("no date") << greeting + R"({"white":"A","black":"B","result":"1-0"}})";
}

void TestPresentationFormat::refusesHostMessages()
{
    QFETCH(QByteArray, bytes);
    QVERIFY(!readHostMessage(bytes));
}

// The largest possible view and the largest possible evaluations are messages.
void TestPresentationFormat::largestMessagesFit()
{
    SharedView view{18000, std::vector<std::string>(kLongestSharedLine, "e7e8q"), std::vector<Mark>(kMostMarks, {63, 63, 7}),
                    std::vector<Mark>(kMostMarks, {63, 62, 7})};
    QVERIFY(readPlayerMessage(writePlayerMessage(ShowView{view})));
    const SharedVariation variation{{false, -kHighestCentipawns}, std::vector<std::string>(kLongestSharedVariation, "e7e8q")};
    const SharedEvaluation evaluation{18000, std::vector<std::string>(kLongestSharedLine, "e7e8q"), false,
                                      kDeepestSearch, std::vector(kMostSharedVariations, variation)};
    const QByteArray bytes = writePlayerMessage(ShareEvaluations{std::vector(kMostEvaluationsPerMessage, evaluation)});
    QVERIFY(bytes.size() <= kLargestPlayerMessage);
    QVERIFY(readPlayerMessage(bytes));
}

void TestPresentationFormat::viewsThatFit()
{
    const core::Game game = gameOf(kFoolsMate);
    QVERIFY(fits(game, SharedView{}));
    QVERIFY(fits(game, SharedView{4}));
    QVERIFY(!fits(game, SharedView{5}));
    QVERIFY(!fits(game, SharedView{-1}));
    QVERIFY(fits(game, SharedView{2, {"a2a3", "b8c6"}}));
    QVERIFY(!fits(game, SharedView{2, {"b8c6"}})); // White is to move.
    QVERIFY(!fits(game, SharedView{4, {"e1f2"}})); // mate
    QVERIFY(!fits(game, SharedView{0, std::vector<std::string>(kLongestSharedLine + 1, "e2e4")}));
    QVERIFY(fits(game, SharedView{0, {}, std::vector<Mark>(kMostMarks, {0, 0, 0})}));
    QVERIFY(!fits(game, SharedView{0, {}, std::vector<Mark>(kMostMarks + 1, {0, 0, 0})}));
    QVERIFY(!fits(game, SharedView{0, {}, {{0, 1, 0}}}));
    QVERIFY(!fits(game, SharedView{0, {}, {}, {{0, 0, 0}}}));
    QVERIFY(!fits(game, SharedView{0, {}, {}, {{0, 64, 0}}}));
    QVERIFY(!fits(game, SharedView{0, {}, {}, {{0, 1, kMarkColors}}}));
}

void TestPresentationFormat::evaluationsThatFit()
{
    const core::Game game = gameOf(kFoolsMate);
    const SharedVariation start{{false, 20}, {"e2e4", "e7e5", "g1f3"}};
    QVERIFY(fits(game, SharedEvaluation{0, {}, true, 20, {start}}));
    QVERIFY(!fits(game, SharedEvaluation{0, {}, true, 20, {}}));
    QVERIFY(!fits(game, SharedEvaluation{0, {"e2e4"}, true, 20, {start}})); // The game has no lines.
    QVERIFY(!fits(game, SharedEvaluation{0, {}, true, 20, {{{false, 0}, {"e2e5"}}}}));
    QVERIFY(!fits(game, SharedEvaluation{5, {}, true, 20, {start}}));
    QVERIFY(fits(game, SharedEvaluation{4, {}, true, 0, {{{true, 0, false}, {}}}}));
    QVERIFY(!fits(game, SharedEvaluation{0, {}, true, 20, std::vector(kMostSharedVariations + 1, start)}));
    QVERIFY(!fits(game, SharedEvaluation{0, {}, true, 20, {{{false, 0, true}, {}}}})); // White mates without a mate
    QVERIFY(fits(game, SharedEvaluation{1, {"e7e6"}, false, 20, {{{false, 5}, {"d2d4"}}}}));
    QVERIFY(!fits(game, SharedEvaluation{1, {"e7e6"}, false, 20, {{{false, 5}, {"d7d5"}}}}));
}

void TestPresentationFormat::presentedGame()
{
    core::Game game = gameOf("[White \"Anna\"]\n[Black \"Ben\"]\n[Event \"Test\"]\n\n"
                             "1. f3 {weak} e5 (1... d5) 2. g4 Qh4# 0-1\n");
    const std::optional<QString> pgn = writePresentedGame(game);
    QVERIFY(pgn);
    QVERIFY(!pgn->contains(u"weak"));
    QVERIFY(!pgn->contains(u"d5"));
    const std::optional<core::Game> read = readPresentedGame(*pgn);
    QVERIFY(read);
    QCOMPARE(read->mainLine().size(), 5u);
    QCOMPARE(read->result(), core::Result::BlackWins);
    QCOMPARE(read->header("Event"), "Test");
    QCOMPARE(presentationInfo(*read).white, "Anna");
    QCOMPARE(presentationInfo(*read).result, "0-1");

    // From a position, and abandoned without a result, which still counts as finished
    core::Game position = gameOf("[FEN \"4k3/8/8/8/8/8/4P3/4K3 w - - 0 1\"]\n[SetUp \"1\"]\n[Termination \"abandoned\"]\n\n1. e4 *\n");
    QVERIFY(position.isFinished());
    QVERIFY(readPresentedGame(*writePresentedGame(position)));

    // Not finished
    QVERIFY(!writePresentedGame(gameOf("1. e4 e5 *\n")));
}

// Invisible characters in a name, or one cut in half at the limit, must not make the presentation impossible.
void TestPresentationFormat::informationIsPlainText()
{
    core::Game game = gameOf(kFoolsMate);
    game.setHeader("White", "Anna\u200B Beispiel\u00AD");
    game.setHeader("Black", std::string(99, 'b') + "\U0001F600");
    const PresentationInfo info = presentationInfo(game);
    QVERIFY(isValid(info));
    QCOMPARE(info.white, QStringLiteral("Anna Beispiel"));
    QCOMPARE(info.black, QString(99, u'b'));
    const std::optional<HostMessage> greeting = readHostMessage(writeHostMessage(Greeting{kProtocolVersion, std::nullopt, false, info}));
    QVERIFY(greeting && std::get<Greeting>(*greeting).presentation == info);
    // What the guest reads is the same.
    const std::optional<core::Game> read = readPresentedGame(*writePresentedGame(game));
    QVERIFY(read);
    QVERIFY(presentationInfo(*read) == info);
    // Damaged text, for example from another encoding
    game.setHeader("White", "Anna \xEF\xBF\xBD Beispiel");
    QVERIFY(isValid(presentationInfo(game)));
    QCOMPARE(presentationInfo(game).white, QStringLiteral("Anna  Beispiel"));
}

void TestPresentationFormat::refusesPresentedGames_data()
{
    QTest::addColumn<QString>("pgn");
    QTest::newRow("empty") << QString();
    QTest::newRow("open") << QStringLiteral("1. e4 e5 *\n");
    QTest::newRow("illegal move") << QStringLiteral("1. e4 e4 1-0\n");
    QTest::newRow("two games") << QStringLiteral("1. e4 1-0\n\n1. d4 0-1\n");
    QTest::newRow("contradiction") << QStringLiteral("[Result \"1-0\"]\n\n1. e4 0-1\n");
    QTest::newRow("unclosed comment") << QStringLiteral("1. e4 {open 1-0\n");
    QTest::newRow("only a position") << QStringLiteral("[FEN \"4k3/8/8/8/8/8/4P3/4K3 w - - 0 1\"]\n[SetUp \"1\"]\n\n*\n");
    QTest::newRow("variant") << QStringLiteral("[Variant \"Chess960\"]\n\n1. e4 1-0\n");
    QTest::newRow("too long") << QStringLiteral("[Event \"%1\"]\n\n1. e4 1-0\n").arg(QString(kLongestPresentedGame, u'a'));
    QTest::newRow("not text") << QString::fromLatin1("\x01\x02\x03");
}

void TestPresentationFormat::refusesPresentedGames()
{
    QFETCH(QString, pgn);
    QVERIFY(!readPresentedGame(pgn));
}

void TestPresentationFormat::rulesDecideWhoLeads()
{
    PresentationRules rules;
    QVERIFY(!rules.takeControl(0, 0));
    QVERIFY(!rules.mayShow(0));
    QVERIFY(rules.start(1));
    QVERIFY(!rules.start(0)); // too late
    QCOMPARE(rules.state().leader, 1);
    QCOMPARE(rules.state().source, 1);
    QVERIFY(rules.mayShow(1));
    QVERIFY(!rules.mayShow(0));
    QVERIFY(rules.mayShare(1, true));
    const int epoch = rules.state().epoch;
    // Both requests know the same epoch, only the first one counts.
    QVERIFY(rules.takeControl(0, epoch));
    QVERIFY(!rules.handOver(1, epoch));
    QCOMPARE(rules.state().leader, 0);
    QVERIFY(rules.mayShare(1, true));
    QVERIFY(!rules.mayShare(1, false));
    QVERIFY(rules.mayShare(0, false));
    QVERIFY(!rules.handOver(1, rules.state().epoch)); // not the leader
    QVERIFY(rules.handOver(0, rules.state().epoch));
    QCOMPARE(rules.state().leader, 1);
    QVERIFY(rules.welcome());
    QCOMPARE(rules.state().audience, 1);
    QVERIFY(rules.end(0));
    QVERIFY(!rules.isActive());
    QCOMPARE(rules.state().endedBy, 0);
    QVERIFY(!rules.end(1));
    QVERIFY(!rules.welcome());
    QVERIFY(!rules.stop());
}

QTEST_GUILESS_MAIN(TestPresentationFormat)
#include "tst_presentation_format.moc"
