// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/game_analysis.h"
#include "coach/coach.h"
#include "friend/friend_game.h"
#include "tests/app/app_window.h"
#include "tests/app/friend/memory_rooms.h"

#include <QPointingDevice>

// Files that one player has on the own device. Two windows with the same folder are two windows of one app.
class DataFolder
{
public:
    DataFolder() = default;

    // Runs something as an app with this folder.
    template<typename Function>
    auto with(Function function) const
    {
        const QByteArray before = qgetenv("XDG_DATA_HOME");
        qputenv("XDG_DATA_HOME", folder_.path().toUtf8());
        struct Restore
        {
            QByteArray value;
            ~Restore() { qputenv("XDG_DATA_HOME", value); }
        } restore{before};
        return function();
    }
    QString seatFile() const { return folder_.path() + QStringLiteral("/OwlMate/OwlMate/friend-game.json"); }
    QString path() const { return folder_.path(); }

private:
    QTemporaryDir folder_;
};

// The app of one of the two players
class FriendWindow : public AppWindow
{
public:
    FriendWindow(const RoomWays &rooms, const EngineProvider &engines = withoutEngine(), bool isPhone = false)
        : AppWindow(withoutInternet(), engines, rooms, isPhone)
    {
    }

    static std::unique_ptr<FriendWindow> create(const DataFolder &folder, const RoomWays &rooms,
                                                const EngineProvider &engines = withoutEngine(), bool isPhone = false)
    {
        return folder.with([&] { return std::make_unique<FriendWindow>(rooms, engines, isPhone); });
    }

    FriendGame *game() { return singleton<FriendGame>("FriendGame"); }
    GameAnalysis *analysis() { return singleton<GameAnalysis>("GameAnalysis"); }
    Coach *coach() { return singleton<Coach>("Coach"); }
    QString view() { return window()->property("view").toString(); }
    bool shows(const QString &text) { return itemWithText(text) != nullptr; }

    // Clicks a button, wherever it is on a page that scrolls.
    void press(const QString &text)
    {
        QQuickItem *button = findButton(window()->contentItem(), text);
        if (!button)
            qFatal("There is no %s", qPrintable(text));
        activate();
        window()->grabWindow(); // settles the layout
        // The page only scrolls to a control that gets the focus.
        button->setFocus(false);
        button->forceActiveFocus(Qt::TabFocusReason);
        click(button);
    }

    // Shortcuts only work in the window that is active.
    void key(Qt::Key key, Qt::KeyboardModifiers modifiers = {})
    {
        activate();
        QTest::keyClick(window(), key, modifiers);
    }
    void activate()
    {
        window()->requestActivate();
        if (!QTest::qWaitForWindowActive(window()))
            qFatal("The window does not become active");
    }

    void touch(const char *from, const char *to)
    {
        static QPointingDevice *finger = QTest::createTouchDevice();
        QTest::touchEvent(window(), finger).press(0, square(from));
        QTest::touchEvent(window(), finger).move(0, (square(from) + square(to)) / 2);
        QTest::touchEvent(window(), finger).move(0, square(to));
        QTest::touchEvent(window(), finger).release(0, square(to));
    }

    // Move by two clicks
    void clickMove(const char *from, const char *to)
    {
        click(from);
        click(to);
    }

    static QQuickItem *findButton(QQuickItem *root, const QString &text)
    {
        if (!root->isVisible() || !root->isEnabled())
            return nullptr;
        if (root->inherits("QQuickAbstractButton") && root->property("text").toString() == text)
            return root;
        for (QQuickItem *child : root->childItems()) {
            if (QQuickItem *found = findButton(child, text))
                return found;
        }
        return nullptr;
    }

    int moves() { return static_cast<int>(session()->game().mainLine().size()) - 1; }
};

// Two apps on two devices, connected in memory with a simulated time. Anna has the room and White.
class TwoFriends
{
public:
    explicit TwoFriends(const EngineProvider &engines = AppWindow::withoutEngine())
        : TwoFriends(engines, [](MemoryRooms &rooms) { return rooms.ways(); })
    {
    }
    // With another way into a room. It may use the simulated time.
    TwoFriends(const EngineProvider &engines, const std::function<RoomWays(MemoryRooms &)> &ways)
        : anna(FriendWindow::create(annasFolder, ways(rooms), engines)), ben(FriendWindow::create(bensFolder, ways(rooms), engines))
    {
        // Most tests are about something else than the question before the first room.
        QSettings().setValue(QStringLiteral("friend/keepsGames"), false);
        if (!anna->open() || !ben->open())
            qFatal("The windows do not open");
    }

    // Lets time pass and everything arrive that is on its way.
    void pass(room::milliseconds duration = {})
    {
        for (int i = 0; i < 4; ++i) {
            rooms.time.advance(i == 0 ? duration : room::milliseconds(0));
            QCoreApplication::processEvents();
        }
    }

    void createRoom(int seconds = 0, int increment = 0, bool checks = true, FriendGame::Color color = FriendGame::White)
    {
        anna->game()->setName(QStringLiteral("Anna"));
        anna->game()->createRoom(seconds, increment, color, checks);
        pass();
    }
    void invite()
    {
        ben->game()->setName(QStringLiteral("Ben"));
        ben->game()->enter(anna->game()->outgoing());
        pass();
    }
    void begin(int seconds = 0, int increment = 0, bool checks = true)
    {
        createRoom(seconds, increment, checks);
        invite();
        ben->game()->join();
        pass();
        if (anna->game()->state() != FriendGame::Playing || ben->game()->state() != FriendGame::Playing)
            qFatal("The game does not begin");
    }

    FriendWindow &toMove() { return anna->game()->isOwnTurn() ? *anna : *ben; }

    // Both see every move before the next one.
    void play(std::initializer_list<std::pair<const char *, const char *>> moves)
    {
        for (const auto &[from, to] : moves) {
            const int before = anna->moves();
            toMove().clickMove(from, to);
            pass();
            if (anna->moves() != before + 1 || ben->moves() != before + 1)
                qFatal("Nobody can move from %s to %s", from, to);
        }
    }

    QStringList errors() const { return (anna ? anna->errors() : QStringList()) + (ben ? ben->errors() : QStringList()); }

    MemoryRooms rooms;
    DataFolder annasFolder;
    DataFolder bensFolder;
    std::unique_ptr<FriendWindow> anna;
    std::unique_ptr<FriendWindow> ben;
};
