// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/app/friend/presentation_screenshots.h"

#include "core/notation/pgn_reader.h"
#include "presentation/presentation.h"
#include "tests/app/friend/friend_window.h"

#include <QDir>
#include <QSettings>

namespace {

const char *kOpera = R"([Event "Paris"]
[White "Morphy"]
[Black "Duke Karl / Count Isouard"]
[Date "1858.??.??"]
[Result "1-0"]

1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7 8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5
11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7 14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8# 1-0
)";

class PresentationAlbum
{
public:
    explicit PresentationAlbum(const QString &folder) : folder_(folder)
    {
        folder_.mkpath(QStringLiteral("."));
    }

    void save(FriendWindow &app, const QString &name)
    {
        app.activate();
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(375, 812), QSize(360, 800)}) {
                for (const int textSize : {100, 200}) {
                    if (textSize == 200 && (mode == Appearance::Dark || size.width() > 400))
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

private:
    QDir folder_;
};

Presentation *presentationOf(FriendWindow &app)
{
    return app.singleton<Presentation>("Presentation");
}

} // namespace

void savePresentation(const QString &folder)
{
    PresentationAlbum album(QDir(folder).filePath(QStringLiteral("presentation")));
    {
        TwoFriends friends(engineProgram(QStringLiteral(TEST_ENGINE)));
        FriendWindow &anna = *friends.anna;
        FriendWindow &ben = *friends.ben;
        friends.begin();
        friends.play({{"e2", "e4"}, {"e7", "e5"}, {"f1", "c4"}, {"b8", "c6"}, {"d1", "h5"}, {"g8", "f6"}, {"h5", "f7"}});
        album.save(anna, QStringLiteral("01-over"));
        anna.press(QStringLiteral("Gemeinsam analysieren"));
        friends.pass();
        AppWindow::waitUntil([&] { friends.pass(); return ben.analysis()->state() == GameAnalysis::Finished; });
        anna.session()->goTo(static_cast<int>(anna.session()->game().mainLine()[5]));
        anna.drag("d1", "h5", Qt::RightButton);
        anna.click("f7", Qt::RightButton);
        // The follower shows the leader's view in the next turn of the event loop.
        friends.pass();
        friends.pass();
        if (!ben.session()->isSteered())
            qFatal("Ben does not follow Anna");
        album.save(anna, QStringLiteral("02-leading"));
        album.save(ben, QStringLiteral("03-following"));
        ben.press(QStringLiteral("Umsehen"));
        friends.pass();
        album.save(ben, QStringLiteral("04-looking-around"));
        ben.press(QStringLiteral("Folgen"));
        presentationOf(anna)->setInBackground(true);
        friends.pass();
        album.save(ben, QStringLiteral("05-leader-away"));
        presentationOf(anna)->setInBackground(false);
        anna.press(QStringLiteral("Beenden"));
        friends.pass();
        album.save(ben, QStringLiteral("06-ended"));
    }
    QSettings().clear();
    {
        TwoFriends friends(engineProgram(QStringLiteral(TEST_ENGINE)));
        FriendWindow &anna = *friends.anna;
        FriendWindow &ben = *friends.ben;
        anna.session()->setGame(core::readPgn(kOpera).games.front());
        anna.game()->setName(QStringLiteral("Anna Beispiel"));
        anna.key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        album.save(anna, QStringLiteral("07-present"));
        anna.press(QStringLiteral("Einladung erstellen"));
        friends.pass();
        album.save(anna, QStringLiteral("08-present-inviting"));
        friends.invite();
        ben.window()->setProperty("view", QStringLiteral("friend"));
        album.save(ben, QStringLiteral("09-present-invited"));
        ben.game()->join();
        friends.pass();
        friends.pass();
        AppWindow::waitUntil([&] { friends.pass(); return ben.analysis()->state() == GameAnalysis::Finished; });
        album.save(ben, QStringLiteral("10-present-following"));
        anna.session()->setGame(core::readPgn("1. e4 *").games.front());
        friends.pass();
        album.save(anna, QStringLiteral("11-open-game"));
        QStringList errors = anna.errors() + ben.errors();
        if (!errors.isEmpty())
            qWarning().noquote() << errors.join(u'\n');
    }
}
