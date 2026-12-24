// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/app/friend/friend_screenshots.h"

#include "friend/direct/direct_rooms.h"
#include "tests/app/friend/friend_window.h"
#include "tests/app/friend/link_network.h"

#include <QDir>
#include <QSettings>

using namespace std::chrono_literals;

namespace {

// Two apps with the texts that they really exchange, over an invented network and with simulated time
class FriendAlbum
{
public:
    explicit FriendAlbum(const QString &folder) : folder_(folder)
    {
        folder_.mkpath(QStringLiteral("."));
        ways_ = directRooms({.createLink = [this](connections::Side) { return network.createLink(); }});
        ways_.time = std::shared_ptr<room::TimeSource>(&time, [](room::TimeSource *) { });
        anna = start(annasFolder_);
        ben = start(bensFolder_);
    }

    std::unique_ptr<FriendWindow> start(const DataFolder &folder)
    {
        auto app = FriendWindow::create(folder, ways_);
        app->open();
        QTest::mouseMove(app->window(), {600, 850});
        app->window()->setProperty("view", QStringLiteral("friend"));
        return app;
    }
    void restartBen()
    {
        ben.reset();
        pass();
        ben = start(bensFolder_);
    }

    void pass(room::milliseconds duration = {})
    {
        for (int i = 0; i < 8; ++i) {
            time.advance(i == 0 ? duration : 0ms);
            QCoreApplication::processEvents();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }
        QTest::qWait(150); // The clocks are drawn again every tenth of a second.
    }
    template<typename Condition>
    void until(const Condition &condition)
    {
        if (!AppWindow::waitUntil([&] { pass(); return condition(); }))
            qFatal("It does not come this far.");
    }

    void createRoom(int seconds, int increment)
    {
        anna->game()->setName(QStringLiteral("Anna Beispiel"));
        ben->game()->setName(QStringLiteral("Bernd"));
        anna->game()->createRoom(seconds, increment, FriendGame::White, true);
        until([this] { return !anna->game()->outgoing().isEmpty(); });
    }
    void connectApps()
    {
        ben->game()->enter(anna->game()->outgoing());
        until([this] { return !ben->game()->outgoing().isEmpty(); });
        anna->game()->enter(ben->game()->outgoing());
        until([this] { return ben->game()->state() == FriendGame::Invited; });
    }
    void play(std::initializer_list<std::pair<const char *, const char *>> moves, room::milliseconds each = 4s)
    {
        for (const auto &[from, to] : moves) {
            pass(each);
            (anna->game()->isOwnTurn() ? *anna : *ben).clickMove(from, to);
            pass();
        }
    }

    void save(FriendWindow &app, const QString &name, bool allSizes = true)
    {
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            for (const QSize size : {QSize(1360, 860), QSize(480, 640), QSize(375, 812), QSize(812, 375)}) {
                if (!allSizes && size.width() != 375 && size.width() != 1360)
                    continue;
                for (const int textSize : {100, 200}) {
                    if (textSize == 200 && (mode == Appearance::Dark || !allSizes))
                        continue;
                    app.appearance()->setColorMode(mode);
                    app.appearance()->setTextSize(textSize);
                    app.resize(size);
                    QTest::qWait(250); // longer than any animation
                    app.window()->grabWindow().save(folder_.filePath(QStringLiteral("%1-%2x%3-%4%5.png").arg(name).arg(size.width())
                        .arg(size.height()).arg(QLatin1StringView(look), textSize == 200 ? QStringLiteral("-text200") : QString())));
                }
            }
        }
        app.appearance()->setTextSize(100);
        app.resize({1360, 860});
    }

    SimulatedTime time;
    LinkNetwork network;
    std::unique_ptr<FriendWindow> anna;
    std::unique_ptr<FriendWindow> ben;

private:
    QDir folder_;
    RoomWays ways_;
    DataFolder annasFolder_;
    DataFolder bensFolder_;
};

} // namespace

void saveFriend(const QString &folder)
{
    FriendAlbum album(folder);
    FriendWindow &anna = *album.anna;

    album.save(anna, QStringLiteral("01-lobby"));
    anna.press(QStringLiteral("Eigene"));
    anna.press(QStringLiteral("Raum erstellen"));
    album.save(anna, QStringLiteral("02-lobby-name-missing"), false);
    anna.game()->setName(QStringLiteral("Anna Beispiel"));
    anna.press(QStringLiteral("Raum erstellen"));
    QTest::qWait(250);
    album.save(anna, QStringLiteral("02-question-about-saving"));
    anna.press(QStringLiteral("Abbrechen"));
    QTest::qWait(250);
    QSettings().setValue(QStringLiteral("friend/keepsGames"), true);
    anna.window()->setProperty("view", QStringLiteral("friendSettings"));
    album.save(anna, QStringLiteral("03-settings"));
    anna.window()->setProperty("view", QStringLiteral("friend"));

    album.createRoom(60, 0);
    album.save(anna, QStringLiteral("04-inviting"));
    anna.game()->enter(QStringLiteral("Hallo!"));
    album.save(anna, QStringLiteral("05-inviting-wrong-text"), false);
    album.network.hasWay = false;
    album.ben->game()->enter(anna.game()->outgoing());
    album.until([&] { return !album.ben->game()->outgoing().isEmpty(); });
    album.save(*album.ben, QStringLiteral("06-answering"));
    anna.game()->enter(album.ben->game()->outgoing());
    album.pass();
    album.save(anna, QStringLiteral("07-connecting"));
    album.network.hasWay = true;
    album.network.connectAll();
    album.until([&] { return album.ben->game()->state() == FriendGame::Invited; });
    album.save(*album.ben, QStringLiteral("08-invited"));
    album.save(anna, QStringLiteral("09-waiting"), false);

    album.ben->game()->join();
    album.until([&] { return anna.game()->state() == FriendGame::Playing; });
    album.save(anna, QStringLiteral("10-first-move"));
    album.play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}, {"b8", "c6"}, {"f1", "c4"}, {"g8", "f6"}, {"d2", "d3"}, {"f8", "c5"}});
    anna.click("b1");
    album.save(anna, QStringLiteral("11-playing-own-turn"));
    album.save(*album.ben, QStringLiteral("12-playing-black"));
    album.ben->session()->goTo(3);
    album.save(*album.ben, QStringLiteral("13-paged-back"));
    album.ben->session()->goToEnd();
    anna.press(QStringLiteral("Remis anbieten"));
    album.pass();
    album.save(anna, QStringLiteral("14-draw-offered"), false);
    album.save(*album.ben, QStringLiteral("15-draw-offer"));
    album.ben->game()->declineDraw();
    album.pass();
    album.save(anna, QStringLiteral("16-draw-declined"), false);
    anna.press(QStringLiteral("Aufgeben …"));
    QTest::qWait(250);
    album.save(anna, QStringLiteral("17-resign-question"));
    anna.press(QStringLiteral("Weiterspielen"));
    QTest::qWait(250);
    anna.window()->close();
    QTest::qWait(250);
    album.save(anna, QStringLiteral("18-close-question"), false);
    anna.press(QStringLiteral("Weiterspielen"));
    QTest::qWait(250);
    album.pass(32s);
    album.save(anna, QStringLiteral("19-low-time"));

    album.network.hasWay = false;
    album.network.cut();
    album.pass(2s);
    album.save(anna, QStringLiteral("20-friend-away"));
    album.save(*album.ben, QStringLiteral("21-interrupted"));
    album.ben->game()->resign();
    album.save(*album.ben, QStringLiteral("21-resigned-while-interrupted"));
    album.restartBen(); // The game has to go on for the other pictures.
    album.ben->game()->enter(anna.game()->outgoing());
    album.until([&] { return !album.ben->game()->outgoing().isEmpty(); });
    anna.game()->enter(album.ben->game()->outgoing());
    album.network.hasWay = true;
    album.network.connectAll();
    album.until([&] { return album.ben->game()->state() == FriendGame::Playing; });
    album.network.hasWay = false;
    album.network.cut();
    album.pass(1s);
    anna.press(QStringLiteral("Neu verbinden …"));
    album.save(anna, QStringLiteral("22-inviting-again"), false);
    album.ben->press(QStringLiteral("Neu verbinden …"));
    album.save(*album.ben, QStringLiteral("23-answering-again"), false);
    album.restartBen();
    album.save(*album.ben, QStringLiteral("24-returning"));
    album.ben->game()->enter(anna.game()->outgoing());
    album.until([&] { return !album.ben->game()->outgoing().isEmpty(); });
    album.save(*album.ben, QStringLiteral("25-returning-answer"), false);
    anna.game()->enter(album.ben->game()->outgoing());
    album.network.hasWay = true;
    album.network.connectAll();
    album.until([&] { return album.ben->game()->state() == FriendGame::Playing; });

    album.pass(20s);
    album.until([&] { return anna.game()->state() == FriendGame::Over; });
    album.save(anna, QStringLiteral("26-lost-on-time"));
    album.save(*album.ben, QStringLiteral("27-won-on-time"), false);
    album.ben->game()->agreeToRematch();
    album.pass();
    album.save(anna, QStringLiteral("28-rematch-offered"), false);
    anna.press(QStringLiteral("Partie analysieren"));
    album.save(anna, QStringLiteral("29-analysis"));
    anna.window()->setProperty("view", QStringLiteral("friend"));
    album.ben->game()->leave();
    album.pass();
    QTest::qWait(700);
    album.pass();
    album.save(anna, QStringLiteral("30-friend-left"), false);
    anna.game()->leave();
    QTest::qWait(700);

    QSettings().setValue(QStringLiteral("friend/keepsGames"), false);
    album.createRoom(0, 0);
    album.connectApps();
    album.ben->game()->join();
    album.until([&] { return anna.game()->state() == FriendGame::Playing; });
    album.play({{"e2", "e4"}, {"e7", "e5"}});
    anna.game()->resign();
    album.pass();
    album.save(anna, QStringLiteral("31-not-saved"), false);
    anna.window()->close();
    QTest::qWait(250);
    album.save(anna, QStringLiteral("32-question-about-unsaved-game"));
    qWarning().noquote() << (anna.errors() + album.ben->errors()).join(u'\n');
}
