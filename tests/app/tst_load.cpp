// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include "load/game_saver.h"

#include <QClipboard>
#include <QDropEvent>
#include <QFile>
#include <QMimeData>
#include <QtCore/private/qfsfileengine_p.h>

#ifdef Q_OS_UNIX
#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>

namespace {

// Android opens addresses such as content://… for writing without shortening the file.
class AndroidLikeFile : public QFSFileEngine
{
public:
    explicit AndroidLikeFile(const QString &path) : QFSFileEngine(path), path_(path.toLocal8Bit()) {}

    bool open(QIODevice::OpenMode mode, std::optional<QFile::Permissions>) override
    {
        const int file = ::open(path_.constData(), mode & QIODevice::WriteOnly ? O_WRONLY | O_CREAT : O_RDONLY, 0600);
        return file >= 0 && QFSFileEngine::open(mode, file, QFileDevice::AutoCloseHandle);
    }

private:
    QByteArray path_;
};

class AndroidLikeFiles : public QAbstractFileEngineHandler
{
public:
    std::unique_ptr<QAbstractFileEngine> create(const QString &name) const override
    {
        const QString scheme = QStringLiteral("content://");
        return name.startsWith(scheme) ? std::make_unique<AndroidLikeFile>(name.sliced(scheme.size())) : nullptr;
    }
};

} // namespace
#endif

class TestLoad : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(app_.open()); }
    void init() { app_.startOver(); }
    void cleanupTestCase() { QVERIFY2(app_.errors().isEmpty(), qPrintable(app_.errors().join('\n'))); }

    void typedText();
    void damagedInput_data();
    void damagedInput();
    void damagedInputKeepsTheGame();
    void partlyReadable();
    void severalGames();
    void files();
    void clipboard();
    void droppedFile();
    void savedGameIsTheSame();
    void savingFails();
    void savingOverLongerFileOnAndroid();
    void failedSavingKeepsTheOldFile();
    void olderEncodings_data();
    void olderEncodings();
    void errorIsVisibleWhileChoosing();
    void newGameRemovesMessagesAndChoice();
    void markupIsShownAsText();

private:
    QUrl file(const QString &name, const QByteArray &content)
    {
        QFile file(folder_.filePath(name));
        if (file.open(QIODevice::WriteOnly))
            file.write(content);
        return QUrl::fromLocalFile(file.fileName());
    }
    QString view() { return app_.window()->property("view").toString(); }

    AppWindow app_;
    QTemporaryDir folder_;
};

void TestLoad::typedText()
{
    QTest::keyClick(app_.window(), Qt::Key_L, Qt::ControlModifier);
    app_.window()->grabWindow();
    for (const char key : QByteArray("1. e4 e5"))
        QTest::keyClick(app_.window(), key);
    QVERIFY(app_.itemWithText("Erkannt: PGN-Partie"));
    app_.click(app_.itemWithText("Laden"));
    QCOMPARE(view(), "analysis");
    QCOMPARE(app_.session()->game().mainLine().size(), 3);
}

void TestLoad::damagedInput_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("message");
    QTest::newRow("empty") << " " << "noch nichts";
    QTest::newRow("neither") << "Hallo Welt" << "weder PGN noch FEN";
    QTest::newRow("illegal move") << "1. e4 e5 2. Ke3 *" << "Partie 1, Zeile 1: Der Zug „Ke3“";
    QTest::newRow("unclosed comment") << "1. e4 {Hallo" << "Kommentar ist nicht geschlossen";
    QTest::newRow("variant") << "[Variant \"Atomic\"]\n\n1. e4 *" << "Atomic";
    QTest::newRow("without king") << "8/8/8/8/8/8/8/4K3 w - - 0 1" << "fehlt ein König";
    QTest::newRow("wrong side in check") << "4k3/8/8/8/8/8/4R3/4K3 w - - 0 1" << "nicht am Zug ist, steht im Schach";
}

void TestLoad::damagedInput()
{
    QFETCH(QString, text);
    QFETCH(QString, message);
    app_.loader()->loadText(text);
    QCOMPARE(view(), "load");
    QVERIFY2(app_.loader()->error().contains(message), qPrintable(app_.loader()->error()));
    app_.window()->grabWindow();
    QVERIFY(app_.itemWithText(app_.loader()->error()));
}

void TestLoad::damagedInputKeepsTheGame()
{
    app_.drag("e2", "e4");
    app_.loader()->loadText("1. e5");
    QCOMPARE(app_.session()->currentNode(), 1);
}

void TestLoad::partlyReadable()
{
    app_.loader()->loadText("1. e4 e5 (1... Ke6) 2. Nf3 *");
    QCOMPARE(view(), "analysis");
    QVERIFY(app_.loader()->error().isEmpty());
    QVERIFY(app_.loader()->notice().contains("Ke6"));
    app_.window()->grabWindow();
    app_.click(app_.itemWithText("Meldung schließen"));
    QVERIFY(app_.loader()->notice().isEmpty());
}

void TestLoad::severalGames()
{
    app_.loader()->loadText("[White \"Anna\"]\n[Black \"Bernd\"]\n\n1. e4 *\n\n[White \"Clara\"]\n[Black \"Dora\"]\n\n1. d4 d5 1/2-1/2");
    QCOMPARE(view(), "load");
    QCOMPARE(app_.loader()->choices()->count(), 2);
    app_.window()->grabWindow();
    QQuickItem *second = app_.itemWithText("Clara gegen Dora");
    QVERIFY(second);
    app_.click(second);
    QCOMPARE(view(), "analysis");
    QCOMPARE(app_.session()->white().name, "Clara");
    QCOMPARE(app_.loader()->choices()->count(), 0);
}

void TestLoad::files()
{
    app_.loader()->loadFile(file("a.pgn", "[White \"M\xfcller\"]\n\n1. e4 *")); // Latin-1
    QCOMPARE(app_.session()->white().name, "Müller");
    app_.loader()->loadFile(file("b.pgn", "[White \"M\xc3\xbcnch\"]\n\n1. e4 *"));
    QCOMPARE(app_.session()->white().name, "Münch");
    app_.loader()->loadFile(file("empty.pgn", ""));
    QVERIFY(app_.loader()->error().contains("leer"));
    app_.loader()->loadFile(QUrl::fromLocalFile(folder_.filePath("missing.pgn")));
    QVERIFY(app_.loader()->error().contains("nicht öffnen"));
}

void TestLoad::clipboard()
{
    QGuiApplication::clipboard()->setText("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
    QTest::keyClick(app_.window(), Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(app_.board(), "4k3/8/8/8/8/8/8/4K2R");
    QGuiApplication::clipboard()->clear();
    app_.loader()->loadClipboard();
    QVERIFY(app_.loader()->error().contains("Zwischenablage"));
}

void TestLoad::droppedFile()
{
    QMimeData data;
    data.setUrls({file("drop.pgn", "1. d4 *")});
    QDragEnterEvent enter(QPointF(500, 400), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(app_.window(), &enter);
    QVERIFY(enter.isAccepted());
    app_.window()->grabWindow();
    QVERIFY(app_.itemWithText("PGN-Datei hier ablegen"));
    QDropEvent drop(QPointF(500, 400), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(app_.window(), &drop);
    QCOMPARE(app_.session()->game().mainLine().size(), 2);
}

void TestLoad::savedGameIsTheSame()
{
    app_.loader()->loadText("[White \"A/B: *\"]\n[Black \"Zoë\"]\n\n1. e4 {gut} e5 2. Nf3 1-0");
    app_.session()->goTo(1);
    app_.drag("c7", "c5");
    auto *saver = app_.singleton<GameSaver>("GameSaver");
    QCOMPARE(saver->suggestedFileName(), "AB  - Zoë.pgn");
    const QUrl url = QUrl::fromLocalFile(folder_.filePath("saved.pgn"));
    QCOMPARE(saver->save(url), "");

    app_.session()->newGame();
    app_.loader()->loadFile(url);
    QCOMPARE(app_.session()->black().name, "Zoë");
    QCOMPARE(app_.session()->game().mainLine().size(), 4);
    QCOMPARE(app_.session()->game().result(), core::Result::WhiteWins);
    QVERIFY(app_.itemWithText("1… c5"));
}

void TestLoad::savingFails()
{
    auto *saver = app_.singleton<GameSaver>("GameSaver");
    QVERIFY(saver->save(QUrl::fromLocalFile(folder_.filePath("missing/x.pgn"))).contains("nicht speichern"));
}

void TestLoad::savingOverLongerFileOnAndroid()
{
#ifdef Q_OS_UNIX
    const AndroidLikeFiles files;
    const QUrl url = file("android.pgn", QByteArray(5000, 'x'));
    app_.loader()->loadText("1. e4 *");
    QCOMPARE(app_.singleton<GameSaver>("GameSaver")->save(QUrl("content://" + url.toLocalFile())), "");
    QFile saved(url.toLocalFile());
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const QByteArray content = saved.readAll();
    QVERIFY(content.contains("1. e4"));
    QVERIFY(!content.contains('x'));
#else
    QSKIP("Only on Unix, files can be opened like on Android.");
#endif
}

void TestLoad::failedSavingKeepsTheOldFile()
{
#ifdef Q_OS_UNIX
    const QUrl url = file("full.pgn", "1. d4 *");
    app_.loader()->loadExample();
    // As if the disk was full after ten bytes
    rlimit old{};
    getrlimit(RLIMIT_FSIZE, &old);
    const rlimit tiny{10, old.rlim_max};
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    setrlimit(RLIMIT_FSIZE, &tiny);
    const QString problem = app_.singleton<GameSaver>("GameSaver")->save(url);
    setrlimit(RLIMIT_FSIZE, &old);
    std::signal(SIGXFSZ, handler);

    QVERIFY(!problem.isEmpty());
    QFile kept(url.toLocalFile());
    QVERIFY(kept.open(QIODevice::ReadOnly));
    QCOMPARE(kept.readAll(), "1. d4 *");
#else
    QSKIP("The size of files can only be limited on Unix.");
#endif
}

void TestLoad::olderEncodings_data()
{
    QTest::addColumn<QByteArray>("content");
    const QString pgn = QStringLiteral("[White \"Zoë „Müller“ Šik\"]\n\n1. e4 *");
    const auto encoded = [&pgn](QStringConverter::Encoding encoding) {
        return QByteArray(QStringEncoder(encoding, QStringConverter::Flag::WriteBom)(pgn));
    };
    QTest::newRow("UTF-8 with mark") << encoded(QStringConverter::Utf8);
    QTest::newRow("UTF-16 LE") << encoded(QStringConverter::Utf16LE);
    QTest::newRow("UTF-16 BE") << encoded(QStringConverter::Utf16BE);
    QTest::newRow("Windows-1252") << QByteArray("[White \"Zo\xeb \x84M\xfcller\x93 \x8aik\"]\n\n1. e4 *");
}

void TestLoad::olderEncodings()
{
    QFETCH(QByteArray, content);
    app_.loader()->loadFile(file("encoded.pgn", content));
    QCOMPARE(app_.loader()->error(), "");
    QCOMPARE(app_.session()->white().name, "Zoë „Müller“ Šik");
}

void TestLoad::errorIsVisibleWhileChoosing()
{
    app_.loader()->loadText("1. d4 *\n\n1. c4 *");
    app_.loader()->loadText("Hallo Welt");
    app_.window()->grabWindow();
    QVERIFY(!app_.loader()->error().isEmpty());
    QVERIFY(app_.itemWithText(app_.loader()->error()));
    app_.loader()->dismissChoices();
}

void TestLoad::newGameRemovesMessagesAndChoice()
{
    app_.loader()->loadText("1. e4 e5 (1... Ke6) 2. Nf3 *");
    QVERIFY(!app_.loader()->notice().isEmpty());
    app_.loader()->loadText("1. d4 *\n\n1. c4 *");
    QMetaObject::invokeMethod(app_.item("FileDialogs"), "saved", QString("Fehler"));
    app_.window()->grabWindow();
    QVERIFY(app_.itemWithText("Fehler"));
    QTest::keyClick(app_.window(), Qt::Key_N, Qt::ControlModifier);
    QCOMPARE(app_.loader()->notice(), "");
    QCOMPARE(app_.loader()->choices()->count(), 0);
    QVERIFY(!app_.itemWithText("Fehler"));
    QCOMPARE(view(), "analysis");
}

void TestLoad::markupIsShownAsText()
{
    const QString markup = QStringLiteral("<b>fett</b><img src='file:///etc/hostname'>");
    const auto checkAll = [this] {
        app_.window()->grabWindow();
        QList<QQuickItem *> open{app_.window()->contentItem()};
        int texts = 0;
        while (!open.isEmpty()) {
            const QQuickItem *item = open.takeLast();
            open += item->childItems();
            const QVariant format = item->property("textFormat");
            if (!format.isValid())
                continue;
            // Qt draws the example in the empty text field itself.
            if (item->property("text").toString().startsWith("1. e4 e5 2. Nf3"))
                continue;
            ++texts;
            QVERIFY2(format.toInt() == Qt::PlainText, qPrintable(item->property("text").toString()));
        }
        QVERIFY(texts > 0);
    };
    const QString game = "[White \"" + markup + "\"]\n[WhiteElo \"" + markup + "\"]\n[Event \"" + markup + "\"]\n\n1. e4 {" + markup
        + "} e5 (1... c5 {" + markup + "}) *\n\n";
    app_.loader()->loadText(game);
    checkAll();
    QVERIFY(app_.itemWithText(markup));
    app_.loader()->loadText(game + game);
    checkAll();
}

int main(int argc, char **argv)
{
    return runAppTest<TestLoad>(argc, argv);
}
#include "tst_load.moc"
