// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/text_exchange.h"
#include "core/notation/uci.h"
#include "tests/connections/webrtc/room_apps.h"

#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QSocketNotifier>
#include <QTest>
#include <QThread>

#include <csignal>
#include <iostream>
#include <memory>
#include <utility>

using namespace connections;
using namespace std::chrono_literals;
using room::Participant;

namespace {

int movesIn(const Participant &player)
{
    return player.game() ? static_cast<int>(player.game()->confirmedGame().mainLine().size()) - 1 : 0;
}

bool isJoined(const Participant &player)
{
    return player.state() == Participant::State::Joined && player.game();
}

bool playIfPossible(Participant &player)
{
    if (!isJoined(player) || player.game()->unconfirmedMove())
        return false;
    const core::Position &position = room::lastPosition(player.game()->game());
    return position.sideToMove() == player.game()->ownColor() && player.move(position.legalMoves().front());
}

// The app that will sleep. It is this program once more, in a process of its own, and answers every move.
int runSleeper(const QString &role)
{
    TextHostExchange hostTexts;
    TextGuestExchange guestTexts;
    const auto say = [](const QByteArray &line) { std::cout << line.constData() << std::endl; };
    // Only once, because nobody passes on another text after the sleep.
    const auto pass = [&say, passed = std::make_shared<bool>(false)](const QString &text) {
        if (!std::exchange(*passed, true))
            say("text " + text.toUtf8().toBase64());
    };
    QObject::connect(&hostTexts, &TextHostExchange::invitationReady, qApp, pass);
    QObject::connect(&guestTexts, &TextGuestExchange::answerReady, qApp, pass);
    std::unique_ptr<HostApp> host;
    std::unique_ptr<GuestApp> guest;
    if (role == u"host")
        host = std::make_unique<HostApp>(hostTexts);
    else
        guest = std::make_unique<GuestApp>(guestTexts);

    QTimer play;
    QObject::connect(&play, &QTimer::timeout, qApp, [&] {
        if (Participant *player = host ? &host->player : guest->player.get())
            playIfPossible(*player);
    });
    play.start(20ms);

    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly | QIODevice::Unbuffered))
        return 1;
    QSocketNotifier notifier(0, QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, qApp, [&] {
        const QByteArrayList words = input.readLine().trimmed().split(' ');
        if (words[0] == "enter") {
            const QString text = QString::fromUtf8(QByteArray::fromBase64(words[1]));
            if (host)
                hostTexts.enterAnswer(text);
            else
                guestTexts.enterInvitation(text);
        } else if (words[0] == "block") {
            QThread::msleep(words[1].toULong());
        } else {
            QCoreApplication::exit(0);
        }
    });
    return QCoreApplication::exec();
}

} // namespace

// Phones stop the app in the background: iOS the whole process, Android only the event loop, while the threads of the
// library go on. Afterwards the game has to continue by itself. SLEEP_SECONDS=120 in the environment tries out what
// happens to people, without it nothing has to wait.
class TestSleep : public QObject
{
    Q_OBJECT

private slots:
    void gameGoesOnAfterSleep_data()
    {
        QTest::addColumn<QString>("sleeper");
        QTest::addColumn<bool>("wholeProcess");
        QTest::newRow("guest, whole process") << "guest" << true;
        QTest::newRow("host, whole process") << "host" << true;
        QTest::newRow("guest, event loop") << "guest" << false;
        QTest::newRow("host, event loop") << "host" << false;
    }

    void gameGoesOnAfterSleep()
    {
        QFETCH(QString, sleeper);
        QFETCH(bool, wholeProcess);
        const int seconds = std::max(1, qEnvironmentVariableIntValue("SLEEP_SECONDS"));

        TextHostExchange hostTexts;
        TextGuestExchange guestTexts;
        std::unique_ptr<HostApp> host;
        std::unique_ptr<GuestApp> guest;
        QProcess other;
        other.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        const auto pass = [&other, passed = std::make_shared<bool>(false)](const QString &text) {
            if (!std::exchange(*passed, true))
                other.write("enter " + text.toUtf8().toBase64() + '\n');
        };
        connect(&hostTexts, &TextHostExchange::invitationReady, this, pass);
        connect(&guestTexts, &TextGuestExchange::answerReady, this, pass);
        connect(&other, &QProcess::readyReadStandardOutput, this, [&] {
            while (other.canReadLine()) {
                const QString text = QString::fromUtf8(QByteArray::fromBase64(other.readLine().trimmed().mid(5)));
                if (host)
                    hostTexts.enterAnswer(text);
                else
                    guestTexts.enterInvitation(text);
            }
        });
        other.start(QCoreApplication::applicationFilePath(), {"--sleeper", sleeper});
        QVERIFY(other.waitForStarted());
        if (sleeper == u"guest")
            host = std::make_unique<HostApp>(hostTexts);
        else
            guest = std::make_unique<GuestApp>(guestTexts);
        const auto player = [&]() -> Participant * { return host ? &host->player : guest->player.get(); };
        // The other side answers, so two more moves mean that both directions work.
        const auto playBothWays = [&](std::chrono::milliseconds limit) {
            const int before = player() ? movesIn(*player()) : 0;
            return QTest::qWaitFor([&] {
                if (player())
                    playIfPossible(*player());
                return player() && movesIn(*player()) >= before + 3;
            }, limit);
        };
        QVERIFY(playBothWays(30s));

        if (wholeProcess)
            ::kill(static_cast<pid_t>(other.processId()), SIGSTOP);
        else
            other.write("block " + QByteArray::number(seconds * 1000) + '\n');
        QTest::qWait(std::chrono::seconds(seconds));
        QVERIFY(player()->isPlaying());
        if (wholeProcess)
            ::kill(static_cast<pid_t>(other.processId()), SIGCONT);
        QElapsedTimer awake;
        awake.start();
        QVERIFY(playBothWays(90s));
        if (seconds > 1)
            qInfo("Awake again, the game goes on after %lld ms", awake.elapsed());

        other.write("quit\n");
        QVERIFY(other.waitForFinished());
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().value(1) == u"--sleeper")
        return runSleeper(app.arguments().value(2));
    TestSleep test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_sleep.moc"
