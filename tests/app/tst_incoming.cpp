// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_chesscom.h"

#include "analysis/game_analysis.h"
#include "core/notation/pgn_reader.h"
#include "load/file_open_listener.h"
#include "load/game_saver.h"
#include "load/incoming_games.h"
#include "load/received_file_name.h"

#include <QFile>
#include <QFileOpenEvent>

namespace {

const auto kView = QStringLiteral("android.intent.action.VIEW");
const auto kSend = QStringLiteral("android.intent.action.SEND");
const auto kAddress = QStringLiteral("content://com.example.files/document/12");
const auto kAuthority = QStringLiteral("com.example.files");
const auto kRefusal = QStringLiteral("Während einer Partie gegen einen Freund lässt sich keine andere Partie laden. Spiele sie zuerst zu Ende.");
const auto kNotThisWay = QStringLiteral("Diese Datei lässt sich auf diesem Weg nicht öffnen. Wähle sie hier mit „PGN-Datei öffnen“.");
const auto kNothingInside = QStringLiteral("Die andere App hat keine Partie mitgeschickt. Teile eine PGN-Datei, PGN als Text oder einen Partie-Link.");

} // namespace

// Files and texts that a phone hands over: intents of any other app on Android, copies in an inbox on iOS.
class TestIncoming : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void intents_data();
    void intents();
    void sharedTexts_data();
    void sharedTexts();
    void sharedLinkIsLookedUp();
    void fileShowsItsNameAndNoAddress();
    void contents_data();
    void contents();
    void slowFileCanBeStopped();
    void newerWishReplacesTheFile();
    void hangingAppsAreLimited();
    void lockAppliesToEveryWay();
    void lockDuringReading();
    void asksBeforeMovesAreLost();
    void names_data();
    void names();
    void inboxOfIos();
    void inboxWithTheIdentifier();
    void waitsForTheWindow();

private:
    QString view() { return app_->window()->property("view").toString(); }
    qsizetype moveCount() { return static_cast<qsizetype>(app_->session()->game().mainLine().size()) - 1; }
    bool shows(const QString &text)
    {
        app_->window()->grabWindow();
        return app_->itemWithText(text) != nullptr;
    }
    void receiveFile() { incoming_->receive({kView, kAddress, kAuthority, {}}); }
    void finish(const QString &name, const std::optional<QByteArray> &content)
    {
        incoming_->finishReading(asked_.constLast().first, name, content);
        app_->waitForLoader();
    }

    std::unique_ptr<AppWindow> app_;
    std::unique_ptr<IncomingGames> incoming_;
    QList<std::pair<int, QString>> asked_; // files that somebody shall read
};

void TestIncoming::init()
{
    QSettings().clear();
    app_ = std::make_unique<AppWindow>();
    QVERIFY(app_->open({412, 915}));
    asked_.clear();
    incoming_ = std::make_unique<IncomingGames>(app_->loader(), [this](int number, const QString &address) { asked_ << std::pair(number, address); });
}

void TestIncoming::cleanup()
{
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    incoming_.reset();
    app_.reset();
}

void TestIncoming::intents_data()
{
    enum { Ignored, Text, File, Refused, Empty };
    QTest::addColumn<QString>("action");
    QTest::addColumn<QString>("address");
    QTest::addColumn<QString>("authority");
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("result");
    const QString pgn = "1. e4 e5 *";
    QTest::newRow("open a file") << kView << kAddress << kAuthority << "" << int(File);
    QTest::newRow("share a file") << kSend << kAddress << kAuthority << "" << int(File);
    QTest::newRow("share a file with a text") << kSend << kAddress << kAuthority << "Look at this" << int(File);
    QTest::newRow("scheme in capitals") << kView << "CONTENT://com.example.files/1" << kAuthority << "" << int(File);
    QTest::newRow("share a text") << kSend << "" << "" << pgn << int(Text);
    QTest::newRow("icon of the app") << "android.intent.action.MAIN" << "" << "" << "" << int(Ignored);
    QTest::newRow("icon of the app with extras") << "android.intent.action.MAIN" << kAddress << kAuthority << pgn << int(Ignored);
    QTest::newRow("no action") << "" << kAddress << kAuthority << pgn << int(Ignored);
    QTest::newRow("unknown action") << "android.intent.action.EDIT" << kAddress << kAuthority << pgn << int(Ignored);
    // Would let another app choose any file that this one may read
    const QString data = "/data/data/io.github.pauldoenicke.owlmate/files/friend-game.json";
    QTest::newRow("file") << kView << "file://" + data << "" << "" << int(Refused);
    QTest::newRow("shared file") << kSend << "file://" + data << "" << pgn << int(Refused);
    QTest::newRow("path") << kView << data << "" << "" << int(Refused);
    QTest::newRow("link") << kView << "https://www.chess.com/game/live/1" << "www.chess.com" << "" << int(Refused);
    QTest::newRow("resource") << kView << "android.resource://com.example/1" << "com.example" << "" << int(Refused);
    QTest::newRow("resource of this app") << kView << "qrc:/games/opera.pgn" << "" << "" << int(Refused);
    QTest::newRow("no provider") << kView << "content://" << "" << "" << int(Refused);
    QTest::newRow("nonsense") << kView << "%%%\x01" << "" << "" << int(Refused);
    for (const char *own : {"io.github.pauldoenicke.owlmate.qtprovider", "0@io.github.pauldoenicke.owlmate.qtprovider",
                            "IO.github.pauldoenicke.owlmate.qtprovider", "a@b@io.github.pauldoenicke.owlmate.qtprovider"})
        QTest::newRow(own) << kView << QStringLiteral("content://%1/files/friend-game.json").arg(own) << own << "" << int(Refused);
    QTest::newRow("share nothing") << kSend << "" << "" << "" << int(Empty);
    QTest::newRow("share spaces") << kSend << "" << "" << " \n\t" << int(Empty);
    QTest::newRow("open nothing") << kView << "" << "" << pgn << int(Empty);
}

void TestIncoming::intents()
{
    QFETCH(QString, action);
    QFETCH(QString, address);
    QFETCH(QString, authority);
    QFETCH(QString, text);
    QFETCH(int, result);
    incoming_->receive({action, address, authority, text});
    app_->waitForLoader();
    QCOMPARE(asked_.size(), result == 2 ? 1 : 0);
    QCOMPARE(moveCount(), result == 1 ? 2 : 0);
    QCOMPARE(app_->loader()->isBusy(), result == 2);
    QCOMPARE(app_->loader()->error(), result == 3 ? kNotThisWay : result == 4 ? kNothingInside : QString());
    if (result >= 3)
        QVERIFY(shows(app_->loader()->error()));
}

void TestIncoming::sharedTexts_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("moves"); // -1 for an error
    QTest::newRow("PGN") << "[White \"Anna\"]\n\n1. e4 e5 2. Nf3 1-0" << 3;
    QTest::newRow("Windows line breaks") << "[White \"Anna\"]\r\n\r\n1. e4 e5 *\r\n" << 2;
    QTest::newRow("FEN") << "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1" << 0;
    QTest::newRow("nonsense") << "Hallo, wie geht es dir?" << -1;
    QTest::newRow("binary") << QString::fromLatin1("\x00\x01\xff\xfe\x00", 5) << -1;
    QTest::newRow("very long") << QString(300'000, u'(') << -1;
}

void TestIncoming::sharedTexts()
{
    QFETCH(QString, text);
    QFETCH(int, moves);
    incoming_->receive({kSend, {}, {}, text});
    app_->waitForLoader();
    QCOMPARE(app_->loader()->error().isEmpty(), moves >= 0);
    QCOMPARE(moveCount(), std::max(0, moves));
    QCOMPARE(view(), moves >= 0 ? "analysis" : "load");
}

// As the app of Chess.com shares it
void TestIncoming::sharedLinkIsLookedUp()
{
    incoming_->receive({kSend, {}, {}, "Check out this #chess game: Anna vs Ben - https://www.chess.com/live/game/123456789"});
    QVERIFY(app_->loader()->isBusy());
    QCOMPARE(app_->loader()->busyText(), "Partie wird gesucht …");
    QVERIFY(shows("Partie wird gesucht …"));
    app_->loader()->cancel();
}

void TestIncoming::fileShowsItsNameAndNoAddress()
{
    receiveFile();
    QCOMPARE(asked_.constFirst().second, kAddress);
    finish("Große Partie.pgn", "[White \"Anna\"]\n\n1. e4 e5 *");
    QCOMPARE(moveCount(), 2);
    QCOMPARE(view(), "analysis");
    QCOMPARE(app_->session()->fileName(), "Große Partie.pgn");
    QCOMPARE(app_->window()->title(), "Große Partie.pgn – OwlMate");
    // Nothing can be written back there.
    QVERIFY(!app_->session()->hasFile() && !app_->session()->ownsFile());
    QCOMPARE(app_->singleton<GameSaver>("GameSaver")->suggestedFileName(), "Große Partie.pgn");
    app_->window()->setProperty("view", "load");
    QVERIFY(shows("Als PGN speichern"));
    // The next game has nothing to do with it.
    app_->startOver();
    QCOMPARE(app_->window()->title(), "OwlMate");
    QVERIFY(app_->singleton<GameSaver>("GameSaver")->suggestedFileName() != "Große Partie.pgn");
}

void TestIncoming::contents_data()
{
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<QString>("error");
    QTest::newRow("empty") << QByteArray("") << "Die Datei ist leer. Wähle eine andere PGN-Datei.";
    QTest::newRow("no game") << QByteArray("Hallo Welt") << "In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei.";
    // A file is never sent anywhere.
    QTest::newRow("link") << QByteArray("https://www.chess.com/game/live/1") << "In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei.";
    QTest::newRow("name") << QByteArray("magnus") << "In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei.";
    QTest::newRow("picture") << QByteArray("\x89PNG\r\n\x1a\n\0\0\0", 11) << "In dieser Datei steht weder PGN noch FEN. Wähle eine andere Datei.";
    QTest::newRow("too long") << "1. e4 {" + QByteArray(core::kMaxPgnBytes, 'x') + "} *" << "Die Datei ist größer als 32 MB.";
}

void TestIncoming::contents()
{
    QFETCH(QByteArray, content);
    QFETCH(QString, error);
    receiveFile();
    finish("a.pgn", content);
    QVERIFY2(app_->loader()->error().contains(error), qPrintable(app_->loader()->error()));
    QCOMPARE(moveCount(), 0);
    QCOMPARE(app_->session()->fileName(), "");
    // Not readable at all
    receiveFile();
    finish({}, std::nullopt);
    QCOMPARE(app_->loader()->error(), "Die Datei lässt sich nicht öffnen. Prüfe, ob sie noch da ist und du sie lesen darfst.");
}

void TestIncoming::slowFileCanBeStopped()
{
    app_->loader()->fail("Of an earlier file");
    receiveFile();
    QCOMPARE(app_->loader()->error(), "");
    app_->window()->setProperty("view", "analysis"); // The error has opened the view for loading.
    QVERIFY(shows("Datei wird gelesen …"));
    app_->drag("e2", "e4"); // Everything else still works.
    QCOMPARE(moveCount(), 0);
    QVERIFY(app_->session()->isModified());
    app_->click(app_->itemWithText("Abbrechen"));
    QVERIFY(!shows("Datei wird gelesen …"));
    finish("late.pgn", "1. d4 d5 *");
    QCOMPARE(app_->session()->fileName(), "");
    QCOMPARE(app_->session()->currentNode(), 1);
}

void TestIncoming::newerWishReplacesTheFile()
{
    receiveFile();
    app_->load("1. c4 *");
    QCOMPARE(moveCount(), 1);
    finish("late.pgn", "1. d4 d5 *");
    QCOMPARE(moveCount(), 1);

    // Two files, and the first one arrives last.
    receiveFile();
    receiveFile();
    QVERIFY(asked_[1].first != asked_[2].first);
    finish("second.pgn", "1. d4 d5 2. c4 *");
    incoming_->finishReading(asked_[1].first, "first.pgn", QByteArray("1. e4 *"));
    app_->waitForLoader();
    QCOMPARE(app_->session()->fileName(), "second.pgn");
    // Numbers that nobody has given out
    for (const int number : {0, -1, 99}) {
        incoming_->finishReading(number, "x.pgn", QByteArray("1. e4 *"));
        app_->waitForLoader();
    }
    QCOMPARE(moveCount(), 3);
}

// Every file that never arrives keeps a thread and memory.
void TestIncoming::hangingAppsAreLimited()
{
    for (int i = 0; i < 10; ++i)
        receiveFile();
    QCOMPARE(asked_.size(), 3);
    QVERIFY(app_->loader()->error().startsWith("Andere Apps haben mehrere Dateien noch nicht geliefert."));
    QVERIFY(shows(app_->loader()->error()));
    // Every file that arrives makes space for one more, although nobody waits for it any more.
    finish("third.pgn", "1. d4 d5 *");
    QCOMPARE(app_->session()->fileName(), "");
    receiveFile();
    QCOMPARE(asked_.size(), 4);
    QCOMPARE(app_->loader()->error(), "");
    receiveFile();
    QCOMPARE(asked_.size(), 4);
    incoming_->finishReading(asked_[0].first, "first.pgn", std::nullopt);
    receiveFile();
    QCOMPARE(asked_.size(), 5);
}

void TestIncoming::lockAppliesToEveryWay()
{
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    app_->load("1. e4 *");
    analysis->setLocked(true);
    const QList<IncomingIntent> intents{
        {kView, kAddress, kAuthority, {}}, {kSend, kAddress, kAuthority, {}}, {kSend, {}, {}, "1. d4 d5 *"},
        {kSend, {}, {}, "https://www.chess.com/game/live/1"}, {kSend, {}, {}, "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"},
        {kView, "file:///etc/passwd", {}, {}}, {kSend, {}, {}, {}}};
    for (const IncomingIntent &intent : intents) {
        app_->window()->setProperty("view", "analysis");
        incoming_->receive(intent);
        app_->waitForLoader();
        // The view for loading would cover the game, so it must not open either.
        QCOMPARE(view(), "analysis");
        QVERIFY(shows(kRefusal));
        QVERIFY(!app_->loader()->isBusy());
        QCOMPARE(moveCount(), 1);
    }
    QVERIFY(asked_.isEmpty()); // Nothing is even read.
    app_->loader()->loadContent("a.pgn", QByteArray("1. d4 d5 *"));
    app_->waitForLoader();
    QCOMPARE(moveCount(), 1);
    analysis->setLocked(false);
}

void TestIncoming::lockDuringReading()
{
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    receiveFile();
    analysis->setLocked(true);
    QVERIFY(!app_->loader()->isBusy());
    finish("a.pgn", "1. d4 d5 *");
    QCOMPARE(moveCount(), 0);
    analysis->setLocked(false);
    finish("a.pgn", "1. d4 d5 *");
    QCOMPARE(moveCount(), 0);
}

void TestIncoming::asksBeforeMovesAreLost()
{
    app_->drag("e2", "e4");
    for (const char *answer : {"Abbrechen", "Verwerfen"}) {
        receiveFile();
        finish("a.pgn", "1. d4 d5 *");
        QTRY_VERIFY(app_->itemWithText("Verwerfen"));
        QCOMPARE(app_->session()->currentNode(), 1);
        QCOMPARE(app_->session()->fileName(), "");
        app_->click(app_->itemWithText(answer));
        QTRY_VERIFY(!app_->itemWithText("Verwerfen"));
    }
    QCOMPARE(moveCount(), 2);
    QCOMPARE(app_->session()->fileName(), "a.pgn");
}

void TestIncoming::names_data()
{
    QTest::addColumn<QString>("given");
    QTest::addColumn<QString>("expected");
    QTest::newRow("usual") << "Partie 1.pgn" << "Partie 1.pgn";
    QTest::newRow("umlauts") << "Müller – Söhne.pgn" << "Müller – Söhne.pgn";
    QTest::newRow("nothing") << "" << "";
    QTest::newRow("path") << "../../data/x.pgn" << "x.pgn";
    QTest::newRow("path of Windows") << "C:\\Users\\a\\x.pgn" << "x.pgn";
    QTest::newRow("only a folder") << "a/b/" << "";
    QTest::newRow("parent") << ".." << "";
    QTest::newRow("line break") << "a\nb\t.pgn" << "ab.pgn";
    QTest::newRow("turned text") << QString::fromUtf8("a\u202Engp.exe") << "angp.exe";
    QTest::newRow("invisible") << QString::fromUtf8("a\u200B\uFFFD.pgn") << "a.pgn";
    QTest::newRow("forbidden") << "a<b>:\"c\"|?*.pgn" << "abc.pgn";
    QTest::newRow("long") << QString(500, u'x') + ".pgn" << QString(96, u'x') + ".pgn";
    QTest::newRow("long without a kind") << QString(500, u'x') << QString(100, u'x');
    // 96 units would end within the owl.
    QTest::newRow("half a character") << QString(95, u'x') + QString::fromUtf8("🦉") + QString(20, u'x') + ".pgn" << QString(95, u'x') + ".pgn";
}

void TestIncoming::names()
{
    QFETCH(QString, given);
    QFETCH(QString, expected);
    QCOMPARE(receivedFileName(given), expected);
}

// iOS puts a copy there for the app and never deletes it.
void TestIncoming::inboxOfIos()
{
    const QTemporaryDir documents;
    const QString inbox = documents.filePath("Inbox");
    QVERIFY(QDir().mkpath(inbox));
    FileOpenListener listener(app_->loader(), {inbox, documents.filePath("missing")});
    listener.start();
    const auto open = [&](const QString &path, const QByteArray &content) {
        QFile file(path);
        if (file.open(QIODevice::WriteOnly))
            file.write(content);
        file.close();
        QFileOpenEvent event(QUrl::fromLocalFile(path));
        QCoreApplication::sendEvent(QCoreApplication::instance(), &event);
        app_->waitForLoader();
        return QFile::exists(path);
    };
    QVERIFY(!open(inbox + "/Partie-1.pgn", "1. e4 e5 *"));
    QCOMPARE(moveCount(), 2);
    QCOMPARE(app_->session()->fileName(), "Partie-1.pgn");
    QVERIFY(!app_->session()->hasFile()); // It does not exist any more.
    // Damaged ones and those during a game must not stay there forever either.
    QVERIFY(!open(inbox + "/a.pgn", "Hallo"));
    QVERIFY(!app_->loader()->error().isEmpty());
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    analysis->setLocked(true);
    // The lock comes first: when the app refuses, the copy is still there, and nobody has read it.
    bool wasThere = false;
    const auto refused = connect(app_->loader(), &GameLoader::refused, this, [&] { wasThere = QFile::exists(inbox + "/b.pgn"); });
    QVERIFY(!open(inbox + "/b.pgn", "1. d4 *"));
    disconnect(refused);
    QVERIFY(wasThere);
    QCOMPARE(moveCount(), 2);
    analysis->setLocked(false);
    // Everything else belongs to the user.
    QVERIFY(open(documents.filePath("mine.pgn"), "1. d4 d5 2. c4 *"));
    QCOMPARE(moveCount(), 3);
    QVERIFY(app_->session()->hasFile());
    QVERIFY(QDir().mkpath(inbox + "/deeper"));
    QVERIFY(open(inbox + "/deeper/x.pgn", "1. d4 *"));
}

// The other inbox has the identifier of the app in its name, and tools for installing without the App Store change it.
void TestIncoming::inboxWithTheIdentifier()
{
    const QTemporaryDir temporary;
    FileOpenListener listener(app_->loader(), {temporary.filePath("*-Inbox")});
    listener.start();
    const auto stays = [&](const QString &name) {
        const QString path = temporary.filePath(name);
        QFile file(path);
        if (!QDir().mkpath(QFileInfo(path).path()) || !file.open(QIODevice::WriteOnly) || file.write("1. c4 *") < 0)
            qFatal("Cannot write %s", qPrintable(path));
        file.close();
        QFileOpenEvent event(QUrl::fromLocalFile(path));
        QCoreApplication::sendEvent(QCoreApplication::instance(), &event);
        app_->waitForLoader();
        return QFile::exists(path);
    };
    for (const char *name : {"io.github.pauldoenicke.owlmate-Inbox/a.pgn", "io.github.pauldoenicke.owlmate.A1B2C3D4E5-Inbox/a.pgn"}) {
        QVERIFY2(!stays(name), name);
        QCOMPARE(moveCount(), 1);
        QVERIFY(!app_->session()->hasFile());
    }
    for (const char *name : {"a.pgn", "Inbox/a.pgn", "deeper/x-Inbox/a.pgn", "x-Inbox/deeper/a.pgn"})
        QVERIFY2(stays(name), name);
}

void TestIncoming::waitsForTheWindow()
{
    const QTemporaryDir folder;
    QFile file(folder.filePath("start.pgn"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("1. d4 d5 *");
    file.close();
    FileOpenListener listener(app_->loader(), {});
    QFileOpenEvent event(QUrl::fromLocalFile(file.fileName()));
    QVERIFY(listener.eventFilter(qApp, &event));
    app_->waitForLoader();
    QCOMPARE(moveCount(), 0);
    listener.start();
    app_->waitForLoader();
    QCOMPARE(moveCount(), 2);
}

int main(int argc, char **argv)
{
    return runAppTest<TestIncoming>(argc, argv);
}
#include "tst_incoming.moc"
