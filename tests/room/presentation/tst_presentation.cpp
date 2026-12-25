// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/room/room_setup.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "room/presentation/presented_game.h"
#include "room/protocol/json_format.h"

#include <QSignalSpy>

using namespace room;
using namespace std::chrono_literals;
using Role = FollowedPresentation::Role;

namespace {

// Somebody who speaks the protocol directly, as a changed app could.
class RawPlayer
{
public:
    RawPlayer(SimulatedTime &time, RoomHost &host) : m_time(time)
    {
        m_line = std::make_shared<MemoryLine>(time);
        m_line->open(0, [this, &host] { host.add(m_line->createEnd(1)); });
        m_end = m_line->createEnd(0);
        QObject::connect(m_end.get(), &Connection::received, m_end.get(), [this](const QByteArray &bytes) {
            if (const std::optional<HostMessage> message = readHostMessage(bytes))
                received.push_back(*message);
        });
        time.advance({});
    }

    void send(const QByteArray &json)
    {
        m_end->send(json);
        m_time.advance({});
    }
    void send(const PlayerMessage &message) { send(writePlayerMessage(message)); }

    template<typename Message>
    std::vector<Message> all() const
    {
        std::vector<Message> found;
        for (const HostMessage &message : received) {
            if (const auto *content = std::get_if<Message>(&message))
                found.push_back(*content);
        }
        return found;
    }
    template<typename Message>
    std::optional<Message> last() const
    {
        const std::vector<Message> found = all<Message>();
        return found.empty() ? std::nullopt : std::optional(found.back());
    }

    std::vector<HostMessage> received;

private:
    SimulatedTime &m_time;
    std::shared_ptr<MemoryLine> m_line;
    std::unique_ptr<Connection> m_end;
};

SharedView viewAt(int ply, std::vector<std::string> line = {})
{
    return {ply, std::move(line), {{12, 12, 1}}, {{12, 28, 0}}};
}

SharedEvaluation evaluationAt(int ply, int centipawns, std::vector<std::string> moves)
{
    return {ply, {}, true, 20, {{{false, centipawns}, std::move(moves)}}};
}

core::Game operaGame()
{
    const char *pgn = R"([White "Morphy"]
[Black "Duke Karl / Count Isouard"]
[Date "1858.??.??"]
[Result "1-0"]

1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7 8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5
11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7 14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8# 1-0
)";
    return core::readPgn(pgn).games.front();
}

} // namespace

// Presentations between two participants and their host, without network and user interface.
class TestPresentation : public QObject
{
    Q_OBJECT

private slots:
    void init() { m_room = std::make_unique<TestRoom>(); }
    void cleanup() { m_room.reset(); }

    void notDuringTheGame();
    void strangerCannotStartDuringTheGame();
    void afterTheEnd();
    void viewFollows();
    void viewsKeepTheirOrder();
    void handOverAndTakeOver();
    void startingAtTheSameTime();
    void crossingRequestsConvergeOnOneLeader();
    void staleViewOfTheOldLeaderIsDropped();
    void lookingAroundAndFollowingAgain();
    void endsForBoth();
    void rematchEndsIt();
    void evaluationsGoToTheOther();
    void evaluationsOnlyFromTheirSource();
    void wrongViewsAreDropped();
    void pausedIsPassedOn();
    void interruptionAndReturn();
    void leavingEndsIt();
    void presentationRoom();
    void presentationRoomStartsNoGame();
    void absenceEndsIt();
    void lostRequestIsForgotten_data();
    void lostRequestIsForgotten();
    void newcomerGetsNothingOfTheLastGame();
    void damagedPresentedGameOpensNoRoom();
    void dishonestHost_data();
    void dishonestHost();

private:
    TestRoom &room() { return *m_room; }
    Participant &white() { return *room().white.participant; }
    Participant &black() { return *room().black.participant; }
    // Fool's mate, black wins.
    void finishGame()
    {
        room().begin();
        room().play({"f2f3", "e7e5", "g2g4", "d8h4"});
        if (white().isPlaying() || black().isPlaying())
            qFatal("The game has not ended");
    }
    void present()
    {
        finishGame();
        white().startPresentation();
        room().settle();
    }

    std::unique_ptr<TestRoom> m_room;
};

void TestPresentation::notDuringTheGame()
{
    room().begin();
    room().play({"e2e4"});
    QVERIFY(!white().presentationGame());
    white().startPresentation();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::None);
    QCOMPARE(black().presentation().role(), Role::None);
    QVERIFY(white().isPlaying());
    QVERIFY(black().isPlaying());
}

// A changed app asks for it during the game. The host refuses, and the game goes on.
void TestPresentation::strangerCannotStartDuringTheGame()
{
    room().white.join("Anna");
    room().settle();
    RawPlayer ben(room().time, *room().host);
    ben.send(Join{room().secret, "Ben"});
    QVERIFY(white().isPlaying());
    for (const PlayerMessage &request : std::initializer_list<PlayerMessage>{
             StartPresentation{}, TakeControl{1}, ShowView{viewAt(0)}, ShareEvaluations{{evaluationAt(0, 20, {"e2e4"})}}}) {
        ben.send(request);
        QCOMPARE(white().presentation().role(), Role::None);
        QVERIFY(!white().presentation().leaderView());
    }
    QVERIFY(ben.last<PresentationState>());
    QVERIFY(!ben.last<PresentationState>()->active);
    QVERIFY(white().isPlaying());
    QVERIFY(white().move(*core::readUci(core::Position(), "e2e4")));
    room().settle();
    QCOMPARE(white().state(), Participant::State::Joined);
}

void TestPresentation::afterTheEnd()
{
    present();
    QCOMPARE(white().presentation().role(), Role::Leading);
    QCOMPARE(black().presentation().role(), Role::Following);
    QVERIFY(white().presentation().isSource());
    QVERIFY(!black().presentation().isSource());
    // Nothing of it changes the lock.
    QVERIFY(!white().isPlaying());
    QVERIFY(!black().isPlaying());
    // The second request is too late, the first one leads.
    black().startPresentation();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::Leading);
    QCOMPARE(black().presentation().role(), Role::Following);
}

void TestPresentation::viewFollows()
{
    present();
    const SharedView view = viewAt(3, {"d8f6", "e1f2"});
    QVERIFY(!fits(white().game()->game(), viewAt(3, {"e1f2"})));
    white().present(viewAt(2, {"e1f2"})); // not legal there, so not sent
    white().present(view);
    room().settle();
    QVERIFY(black().presentation().leaderView() == view);
    // The follower cannot show anything.
    black().present(viewAt(1));
    room().settle();
    QVERIFY(!white().presentation().leaderView());
}

void TestPresentation::viewsKeepTheirOrder()
{
    present();
    room().white.line->setDelay(30ms);
    room().black.line->setDelay(70ms);
    std::vector<int> seen;
    connect(&black(), &Participant::changed, this, [&] {
        if (const auto &view = black().presentation().leaderView(); view && (seen.empty() || seen.back() != view->ply))
            seen.push_back(view->ply);
    });
    for (int ply = 0; ply <= 4; ++ply) {
        white().present(viewAt(ply));
        room().time.advance(10ms);
    }
    room().time.advance(1s);
    QCOMPARE(seen, (std::vector<int>{0, 1, 2, 3, 4}));
}

void TestPresentation::handOverAndTakeOver()
{
    present();
    white().handOver();
    // At once, before the host has answered
    QCOMPARE(white().presentation().role(), Role::Following);
    room().settle();
    QCOMPARE(white().presentation().role(), Role::Following);
    QCOMPARE(black().presentation().role(), Role::Leading);
    // The source stays the one that started.
    QVERIFY(white().presentation().isSource());

    white().takeControl();
    QCOMPARE(white().presentation().role(), Role::Leading);
    room().settle();
    QCOMPARE(white().presentation().role(), Role::Leading);
    QCOMPARE(black().presentation().role(), Role::Following);
}

void TestPresentation::startingAtTheSameTime()
{
    finishGame();
    room().white.line->setDelay(50ms);
    room().black.line->setDelay(50ms);
    white().startPresentation();
    black().startPresentation();
    room().time.advance(1s);
    const std::array roles{white().presentation().role(), black().presentation().role()};
    QCOMPARE(std::ranges::count(roles, Role::Leading), 1);
    QCOMPARE(std::ranges::count(roles, Role::Following), 1);
    QCOMPARE(white().presentation().state(), black().presentation().state());
}

// The leader hands over while the follower takes over, and both requests cross. Only the first one counts, and both
// end up with the same single leader.
void TestPresentation::crossingRequestsConvergeOnOneLeader()
{
    for (const bool whiteFirst : {true, false}) {
        init();
        present();
        room().white.line->setDelay(whiteFirst ? 10ms : 60ms);
        room().black.line->setDelay(whiteFirst ? 60ms : 10ms);
        white().handOver();
        black().takeControl();
        QCOMPARE(white().presentation().role(), Role::Following);
        QCOMPARE(black().presentation().role(), Role::Leading);
        room().time.advance(1s);
        QCOMPARE(white().presentation().role(), Role::Following);
        QCOMPARE(black().presentation().role(), Role::Leading);
        QCOMPARE(white().presentation().state(), black().presentation().state());

        // Now both want to lead.
        white().takeControl();
        room().time.advance(5ms);
        black().handOver();
        room().time.advance(1s);
        const std::array roles{white().presentation().role(), black().presentation().role()};
        QCOMPARE(std::ranges::count(roles, Role::Leading), 1);
        QCOMPARE(white().presentation().state(), black().presentation().state());
    }
}

void TestPresentation::staleViewOfTheOldLeaderIsDropped()
{
    present();
    room().white.line->setDelay(50ms);
    // The view is on its way when Ben takes over.
    black().takeControl();
    room().time.advance(10ms);
    white().present(viewAt(4));
    room().time.advance(1s);
    QCOMPARE(black().presentation().role(), Role::Leading);
    QVERIFY(!black().presentation().leaderView());
    QCOMPARE(black().state(), Participant::State::Joined);
}

void TestPresentation::lookingAroundAndFollowingAgain()
{
    present();
    white().lookAround(); // only for followers
    QCOMPARE(white().presentation().role(), Role::Leading);
    black().lookAround();
    QCOMPARE(black().presentation().role(), Role::LookingAround);
    white().present(viewAt(2));
    room().settle();
    QCOMPARE(black().presentation().role(), Role::LookingAround);
    QCOMPARE(black().presentation().leaderView()->ply, 2);
    black().followAgain();
    QCOMPARE(black().presentation().role(), Role::Following);
    QCOMPARE(black().presentation().leaderView()->ply, 2);
    // Whoever looks around can take over at once.
    black().lookAround();
    black().takeControl();
    room().settle();
    QCOMPARE(black().presentation().role(), Role::Leading);
    QCOMPARE(white().presentation().role(), Role::Following);
}

void TestPresentation::endsForBoth()
{
    present();
    black().endPresentation();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::None);
    QCOMPARE(black().presentation().role(), Role::None);
    QVERIFY(white().presentation().endedByOther());
    QVERIFY(!black().presentation().endedByOther());
    // It can begin again.
    black().startPresentation();
    room().settle();
    QCOMPARE(black().presentation().role(), Role::Leading);
    QVERIFY(black().presentation().isSource());
}

void TestPresentation::rematchEndsIt()
{
    present();
    white().agreeToRematch();
    black().agreeToRematch();
    room().settle();
    QVERIFY(white().isPlaying());
    QCOMPARE(white().presentation().role(), Role::None);
    QCOMPARE(black().presentation().role(), Role::None);
    QVERIFY(!white().presentationGame());
}

void TestPresentation::evaluationsGoToTheOther()
{
    present();
    std::vector<SharedEvaluation> arrived;
    connect(&black(), &Participant::evaluationsReceived, this,
            [&](const std::vector<SharedEvaluation> &evaluations) { std::ranges::copy(evaluations, std::back_inserter(arrived)); });
    std::vector<SharedEvaluation> evaluations;
    for (int ply = 0; ply <= 4; ++ply)
        evaluations.push_back(evaluationAt(ply, ply * 10, {}));
    evaluations[0].variations[0].moves = {"e2e4", "e7e5"};
    evaluations[4].variations[0].score = {true, 0, false};
    // More than fit into one message
    for (int i = 0; i < 2 * kMostEvaluationsPerMessage; ++i)
        evaluations.push_back(evaluationAt(i % 5, 1, {}));
    white().share(evaluations);
    room().settle();
    QVERIFY(arrived == evaluations);
}

void TestPresentation::evaluationsOnlyFromTheirSource()
{
    present();
    white().handOver();
    room().settle();
    std::vector<std::vector<SharedEvaluation>> toWhite;
    std::vector<std::vector<SharedEvaluation>> toBlack;
    connect(&white(), &Participant::evaluationsReceived, this, [&](const auto &evaluations) { toWhite.push_back(evaluations); });
    connect(&black(), &Participant::evaluationsReceived, this, [&](const auto &evaluations) { toBlack.push_back(evaluations); });
    // Ben leads, so the lines of his board count. The game comes from Anna.
    SharedEvaluation line = evaluationAt(2, 30, {});
    line.forGame = false;
    line.line = {"a2a3"};
    line.variations[0].moves = {"b8c6"};
    black().share({line});
    black().share({evaluationAt(1, 0, {})});
    room().settle();
    QCOMPARE(toWhite.size(), 1u);
    QVERIFY(toWhite.front() == std::vector{line});
    white().share({line}); // Anna does not lead.
    room().settle();
    QVERIFY(toBlack.empty());
    QCOMPARE(white().state(), Participant::State::Joined);
    QCOMPARE(black().state(), Participant::State::Joined);
}

void TestPresentation::wrongViewsAreDropped()
{
    const QByteArray secret = room().secret;
    room().host = std::make_unique<RoomHost>(RoomTerms{.fairPlayChecks = false, .presentedGame = *writePresentedGame(operaGame())},
                                             secret, room().hostDevice);
    room().white.join("Anna");
    room().settle();
    RawPlayer ben(room().time, *room().host);
    ben.send(Join{secret, "Ben"});
    ben.send(StartPresentation{});
    QCOMPARE(white().presentation().role(), Role::Following);
    // Messages that can be read, but do not fit the game. See tst_presentation_format for those that cannot be read.
    for (const PlayerMessage &bad : std::initializer_list<PlayerMessage>{
             ShowView{viewAt(34)}, // beyond the game
             ShowView{viewAt(0, {"e2e5"})},
             ShowView{{0, {}, {{3, 4, 0}}, {}}}, // a square that is an arrow
             ShowView{{0, {}, {}, {{3, 3, 0}}}}, // an arrow that is a square
             ShareEvaluations{{evaluationAt(0, 0, {"e7e5"})}},
             ShareEvaluations{{evaluationAt(0, 0, {"e2e4"}), evaluationAt(40, 0, {})}},
         }) {
        ben.send(bad);
        QCOMPARE(white().state(), Participant::State::Joined);
    }
    QVERIFY(!ben.last<Refused>());
    // Too large to be a message at all: the host closes the connection.
    ben.send(writePlayerMessage(ShowView{viewAt(1)}) + QByteArray(kLargestPlayerMessage, ' '));
    // Nothing of it reached Anna.
    QVERIFY(!white().presentation().leaderView());
    QCOMPARE(white().state(), Participant::State::Joined);
    QCOMPARE(ben.last<Refused>()->reason, Refusal::InvalidMessage);
}

void TestPresentation::pausedIsPassedOn()
{
    present();
    white().setPaused(true);
    room().settle();
    QVERIFY(black().presentation().isOtherPaused());
    white().setPaused(false);
    room().settle();
    QVERIFY(!black().presentation().isOtherPaused());
}

void TestPresentation::interruptionAndReturn()
{
    present();
    white().present(viewAt(3));
    room().settle();
    const int audience = white().presentation().state().audience;
    room().black.line->cut();
    room().settle();
    QCOMPARE(black().state(), Participant::State::Interrupted);
    // The presentation waits.
    QCOMPARE(black().presentation().role(), Role::Following);
    QCOMPARE(white().presentation().role(), Role::Leading);
    room().time.advance(2s);
    QCOMPARE(black().state(), Participant::State::Joined);
    QCOMPARE(black().presentation().role(), Role::Following);
    // Anna learns that she has to tell everything again.
    QCOMPARE(white().presentation().state().audience, audience + 1);
    QCOMPARE(black().presentation().state().audience, audience + 1);
}

void TestPresentation::leavingEndsIt()
{
    present();
    black().leave();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::None);
    QCOMPARE(black().presentation().role(), Role::None);
}

void TestPresentation::presentationRoom()
{
    const core::Game game = operaGame();
    const QByteArray secret = room().secret;
    room().host = std::make_unique<RoomHost>(RoomTerms{.presentedGame = *writePresentedGame(game)}, secret, room().hostDevice);
    room().white.join("Anna");
    room().settle();
    room().black.start();
    room().settle();
    // Before joining, Ben sees what is shown.
    QCOMPARE(black().state(), Participant::State::Invited);
    QVERIFY(black().isPresentationRoom());
    QVERIFY(black().greeting()->presentation == presentationInfo(game));
    QCOMPARE(black().greeting()->presentation->white, "Morphy");
    QVERIFY(!black().greeting()->fairPlayChecks);
    QVERIFY(!black().presentationGame());
    room().black.participant->join("Ben");
    room().settle();
    QVERIFY(black().presentationGame());
    QCOMPARE(core::writePgn(*black().presentationGame()), core::writePgn(*readPresentedGame(*writePresentedGame(game))));
    QCOMPARE(black().presentationGame()->mainLine().size(), game.mainLine().size());

    white().startPresentation();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::Leading);
    QCOMPARE(black().presentation().role(), Role::Following);
    white().present(viewAt(33));
    room().settle();
    QCOMPARE(black().presentation().leaderView()->ply, 33);
    QVERIFY(!white().isPlaying());
    QVERIFY(!black().isPlaying());
}

void TestPresentation::presentationRoomStartsNoGame()
{
    const QByteArray secret = room().secret;
    room().host = std::make_unique<RoomHost>(RoomTerms{.presentedGame = *writePresentedGame(operaGame())}, secret,
                                             room().hostDevice);
    room().white.join("Anna");
    room().black.join("Ben");
    room().settle();
    white().agreeToRematch();
    black().agreeToRematch();
    room().settle();
    QVERIFY(!white().game());
    QVERIFY(!black().game());
    QVERIFY(!white().isPlaying());
    QVERIFY(!white().move(*core::readUci(core::Position(), "e2e4")));
}

// The presentation waits as long as a seat is kept during a game, and not for ever.
void TestPresentation::absenceEndsIt()
{
    present();
    room().black.reachesHost = false;
    room().black.line->cut();
    room().time.advance(4min);
    QCOMPARE(white().presentation().role(), Role::Leading);
    room().time.advance(1min + 1s);
    QCOMPARE(white().presentation().role(), Role::None);
    QVERIFY(!white().presentation().endedByOther());
}

void TestPresentation::lostRequestIsForgotten_data()
{
    QTest::addColumn<bool>("takes");
    QTest::newRow("take over") << true;
    QTest::newRow("hand over") << false;
}

// A request that dies with its connection never reached the host. Afterwards both see what the host has decided.
void TestPresentation::lostRequestIsForgotten()
{
    QFETCH(bool, takes);
    present();
    Participant &asking = takes ? black() : white();
    MemoryLine &line = takes ? *room().black.line : *room().white.line;
    line.freeze();
    if (takes)
        asking.takeControl();
    else
        asking.handOver();
    QCOMPARE(asking.presentation().role(), takes ? Role::Leading : Role::Following);
    room().time.advance(1s);
    line.cut();
    room().time.advance(30s);
    room().settle();
    QCOMPARE(asking.state(), Participant::State::Joined);
    QCOMPARE(white().presentation().role(), Role::Leading);
    QCOMPARE(black().presentation().role(), Role::Following);
    // It can be asked again.
    if (takes)
        asking.takeControl();
    else
        asking.handOver();
    room().settle();
    QCOMPARE(white().presentation().role(), Role::Following);
    QCOMPARE(black().presentation().role(), Role::Leading);
}

// Somebody new takes the seat of a player who is away. The last game is none of her business.
void TestPresentation::newcomerGetsNothingOfTheLastGame()
{
    present();
    white().present(viewAt(2));
    room().settle();
    room().black.reachesHost = false;
    room().black.line->cut();
    room().time.advance(1s);
    QVERIFY(!white().isStrangerToTheGame());
    RawPlayer clara(room().time, *room().host);
    clara.send(Join{room().secret, "Clara"});
    room().settle();
    QVERIFY(clara.last<Joined>());
    QCOMPARE(white().presentation().role(), Role::None);
    // The other one knows that it would be refused.
    QVERIFY(white().isStrangerToTheGame());
    QVERIFY(!white().mayPresent());
    const std::optional<PresentationState> state = clara.last<PresentationState>();
    QVERIFY(!state || !state->active);
    white().present(viewAt(3));
    white().share({evaluationAt(0, 20, {"e2e4"})});
    white().startPresentation();
    room().settle();
    QVERIFY(clara.all<ShowView>().empty());
    QVERIFY(clara.all<ShareEvaluations>().empty());
    QCOMPARE(white().presentation().role(), Role::None);
}

// Never a room for games instead
void TestPresentation::damagedPresentedGameOpensNoRoom()
{
    room().host = std::make_unique<RoomHost>(RoomTerms{.presentedGame = QStringLiteral("1. e4 e4 1-0")}, room().secret,
                                             room().hostDevice);
    RawPlayer clara(room().time, *room().host);
    clara.send(Join{room().secret, "Clara"});
    QVERIFY(!clara.last<Greeting>());
    QVERIFY(!clara.last<Joined>());
    QVERIFY(clara.last<Refused>());
    QCOMPARE(clara.last<Refused>()->reason, Refusal::RoomClosed);
}

void TestPresentation::dishonestHost_data()
{
    QTest::addColumn<QList<QByteArray>>("messages");
    QTest::addColumn<RoomProblem>("problem");
    const QByteArray players = R"("players":[{"name":"Anna","rematch":false},{"name":"Ben","rematch":false}])";
    const QByteArray running = R"({"type":"state",)" + players
        + R"(,"game":{"number":1,"white":1,"from":0,"moves":["e2e4"],"names":["Ben","Anna"]}})";
    const QByteArray ended = R"({"type":"state",)" + players
        + R"(,"game":{"number":1,"white":1,"from":0,"moves":["e2e4"],"names":["Ben","Anna"],)"
          R"("end":{"reason":"aborted"}}})";
    const QByteArray active = writeHostMessage(PresentationState{true, 1, 1, 1});
    const QByteArray info = writeHostMessage(Greeting{kProtocolVersion, std::nullopt, false, presentationInfo(operaGame())});
    const QByteArray emptyRoom = R"({"type":"state",)" + players + "}";
    const QByteArray opera = writeHostMessage(PresentedGame{*writePresentedGame(operaGame())});
    const QByteArray greeting = writeHostMessage(Greeting{});
    const QByteArray next = R"({"type":"state",)" + players
        + R"(,"game":{"number":2,"white":0,"from":0,"moves":[],"names":["Anna","Ben"]}})";

    QTest::newRow("during the game") << QList{greeting, running, active} << RoomProblem::InvalidMessage;
    QTest::newRow("before any game") << QList{greeting, emptyRoom, active} << RoomProblem::InvalidMessage;
    QTest::newRow("game in a room for games") << QList{greeting, ended, opera} << RoomProblem::InvalidMessage;
    QTest::newRow("view beyond the game")
        << QList{greeting, ended, active, writeHostMessage(ShowView{viewAt(5)})} << RoomProblem::InvalidMessage;
    QTest::newRow("illegal evaluation")
        << QList{greeting, ended, active, writeHostMessage(ShareEvaluations{{evaluationAt(0, 0, {"e2e5"})}})}
        << RoomProblem::InvalidMessage;
    // The next game has begun, so the presentation is over.
    QTest::newRow("view during the next game")
        << QList{greeting, ended, active, next, writeHostMessage(ShowView{viewAt(0)})} << RoomProblem::InvalidMessage;
    QTest::newRow("evaluations during the next game")
        << QList{greeting, ended, active, next, writeHostMessage(ShareEvaluations{{evaluationAt(0, 0, {"e2e4"})}})}
        << RoomProblem::InvalidMessage;
    QTest::newRow("presentation during the next game")
        << QList{greeting, ended, active, next, writeHostMessage(PresentationState{true, 1, 1, 3})}
        << RoomProblem::InvalidMessage;
    // It would lock the app.
    QTest::newRow("game in a presentation room") << QList{info, opera, next} << RoomProblem::InvalidMessage;
    QTest::newRow("presentation without its game") << QList{info, emptyRoom, active} << RoomProblem::InvalidMessage;
    QTest::newRow("damaged game")
        << QList{info, writeHostMessage(PresentedGame{"1. e4 e4 1-0"})} << RoomProblem::ImpossibleGame;
    QTest::newRow("other game than announced")
        << QList{info, writeHostMessage(PresentedGame{*writePresentedGame(core::readPgn("1. f3 e5 2. g4 Qh4# 0-1").games.front())})}
        << RoomProblem::ImpossibleGame;
    QTest::newRow("game changes later") << QList{info, opera, writeHostMessage(PresentedGame{opera.left(opera.size() - 10) + "\"}"})}
                                        << RoomProblem::InvalidMessage;
    QTest::newRow("huge game")
        << QList{info, QByteArray(R"({"type":"presentedGame","pgn":")") + QByteArray(kLongestPresentedGame + 1, 'a') + "\"}"}
        << RoomProblem::InvalidMessage;
}

// A changed host claims whatever it wants. The participant only believes what fits the game.
void TestPresentation::dishonestHost()
{
    QFETCH(QList<QByteArray>, messages);
    QFETCH(RoomProblem, problem);
    SimulatedTime time;
    const auto line = std::make_shared<MemoryLine>(time);
    const std::unique_ptr<Connection> host = line->createEnd(1);
    Participant participant([&] { return line->createEnd(0); }, Access{createSecret()}, [] { return AppStatus{}; }, time);
    participant.join("Anna");
    line->open(0, [&] {
        host->send(messages.front());
        host->send("{\"type\":\"joined\",\"seat\":0,\"token\":\"" + createSecret() + "\"}");
        for (const QByteArray &message : messages.mid(1))
            host->send(message);
    });
    time.advance(0s);
    QCOMPARE(participant.state(), Participant::State::Closed);
    QCOMPARE(participant.problem(), problem);
    QCOMPARE(participant.presentation().role(), Role::None);
}

QTEST_GUILESS_MAIN(TestPresentation)
#include "tst_presentation.moc"
