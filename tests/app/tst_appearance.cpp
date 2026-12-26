// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include "pieces/piece_sets.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>

class TestAppearance : public QObject
{
    Q_OBJECT

private slots:
    void modeChangesTheColors();
    void settingsSurviveRestartAndReset();
    void damagedSettingsAreIgnored();
    void boardIsRedrawn();
    void importNamesMissingPieces();
    void importNamesDamagedPieces();
    void dangerousPiecesAreRejected_data();
    void dangerousPiecesAreRejected();
    void harmlessPiecesAreAccepted();
    void importedPiecesSurviveRestart();

private:
    // A new one for every call. Names of tests are no good for it, Windows does not allow every character.
    QUrl pieceFolder()
    {
        const QDir source(":/pieces/angular");
        QDir target(folder_.filePath(QString::number(++folders_)));
        target.mkpath(".");
        for (const QString &file : source.entryList())
            QFile::copy(source.filePath(file), target.filePath(file));
        for (const QString &file : target.entryList(QDir::Files))
            QFile::setPermissions(target.filePath(file), QFile::ReadOwner | QFile::WriteOwner);
        return QUrl::fromLocalFile(target.path());
    }
    static QColor color(AppWindow &app, const char *name)
    {
        return app.singleton<QObject>("Theme")->property(name).value<QColor>();
    }

    QTemporaryDir folder_;
    int folders_ = 0;
};

void TestAppearance::modeChangesTheColors()
{
    AppWindow app;
    QVERIFY(app.open());
    for (const auto mode : {Appearance::Light, Appearance::Dark, Appearance::Light}) {
        app.appearance()->setColorMode(mode);
        QCOMPARE(app.window()->color(), color(app, "window"));
        QCOMPARE(app.window()->color().lightnessF() < 0.5, mode == Appearance::Dark);
        QCOMPARE(app.window()->grabWindow().pixelColor(300, 850), app.window()->color());
    }
    QVERIFY2(app.errors().isEmpty(), qPrintable(app.errors().join('\n')));
}

void TestAppearance::settingsSurviveRestartAndReset()
{
    {
        AppWindow app;
        app.appearance()->setColorMode(Appearance::Dark);
        app.appearance()->setDarkSquares("#123456");
        app.appearance()->setCoordinates(false);
        app.appearance()->setPieceSet("angular");
        app.appearance()->setTextSize(150);
    }
    {
        AppWindow app;
        QCOMPARE(app.appearance()->colorMode(), Appearance::Dark);
        QCOMPARE(app.appearance()->darkSquares(), QColor("#123456"));
        QCOMPARE(app.appearance()->coordinates(), false);
        QCOMPARE(app.appearance()->pieceSet(), "angular");
        QCOMPARE(app.appearance()->textSize(), 150);
        app.appearance()->reset();
    }
    AppWindow app;
    QCOMPARE(app.appearance()->colorMode(), Appearance::System);
    QCOMPARE(app.appearance()->darkSquares(), QColor("#769455"));
    QCOMPARE(app.appearance()->textSize(), 100);
}

void TestAppearance::damagedSettingsAreIgnored()
{
    QSettings settings;
    settings.setValue("appearance/accent", "no color");
    settings.setValue("appearance/textSize", 9000);
    settings.setValue("appearance/colorMode", 77);
    settings.setValue("appearance/pieceSet", "deleted");
    settings.setValue("window/geometry", QRect(90000, 90000, 5, 5));
    AppWindow app;
    QVERIFY(app.open());
    QCOMPARE(app.appearance()->accent(), QColor("#7fae4b"));
    QCOMPARE(app.appearance()->textSize(), 200);
    QCOMPARE(app.appearance()->colorMode(), Appearance::Dark);
    QVERIFY(!app.singleton<PieceSets>("PieceSets")->image("deleted", "wK").isEmpty());
    settings.clear();
}

void TestAppearance::boardIsRedrawn()
{
    AppWindow app;
    QVERIFY(app.open());
    const auto pixel = [&app](const char *square) { return app.window()->grabWindow().pixelColor(app.square(square)); };
    const QImage before = app.window()->grabWindow();
    app.appearance()->setLightSquares("#ff0000");
    app.appearance()->setDarkSquares("#0000ff");
    QCOMPARE(pixel("e4"), QColor("#ff0000"));
    QCOMPARE(pixel("d4"), QColor("#0000ff"));
    app.appearance()->reset();
    app.appearance()->setPieceSet("angular");
    QVERIFY(app.window()->grabWindow() != before);
    app.appearance()->reset();
}

void TestAppearance::importNamesMissingPieces()
{
    const QUrl folder = pieceFolder();
    QFile::remove(folder.toLocalFile() + "/wQ.svg");
    QFile::remove(folder.toLocalFile() + "/bP.svg");
    PieceSets sets;
    const QString problem = sets.importFolder(folder);
    QVERIFY2(problem.contains("Weiße Dame (wQ), Schwarzer Bauer (bP)"), qPrintable(problem));
    QVERIFY(!sets.hasImported());
    QVERIFY(sets.importFolder(QUrl::fromLocalFile(folder_.filePath("nowhere"))).contains("Keine Figuren gefunden"));
}

void TestAppearance::importNamesDamagedPieces()
{
    const QUrl folder = pieceFolder();
    for (const char *name : {"/bN.svg", "/bB.svg"}) {
        QFile file(folder.toLocalFile() + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(qstrcmp(name, "/bN.svg") == 0 ? QByteArray("no picture") : QByteArray(400 * 1024, ' '));
    }
    PieceSets sets;
    const QString problem = sets.importFolder(folder);
    QVERIFY2(problem.contains("Nicht lesbar: Schwarzer Springer (bN)"), qPrintable(problem));
    QVERIFY2(problem.contains("Größer als 300 KB: Schwarzer Läufer (bB)"), qPrintable(problem));
}

void TestAppearance::dangerousPiecesAreRejected_data()
{
    QTest::addColumn<QByteArray>("content");
    const QByteArray begin = R"(<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 45 45">)";
    const QByteArray end = "</svg>";
    QTest::newRow("local file") << begin + R"(<image width="45" height="45" xlink:href="file:///etc/hostname"/>)" + end;
    QTest::newRow("external reference") << begin + R"(<use href="other.svg#x"/>)" + end;
    QTest::newRow("external color") << begin + R"svg(<path fill="url(http://example.org/a.svg#x)" d="M0 0h9v9z"/>)svg" + end;
    QTest::newRow("style sheet") << begin + "<style>@import 'a.css';</style>" + end;
    QByteArray entities = R"(<!DOCTYPE svg [<!ENTITY a0 "aaaaaaaaaa">)";
    for (int i = 1; i < 10; ++i)
        entities += "<!ENTITY a" + QByteArray::number(i) + " \"" + ("&a" + QByteArray::number(i - 1) + ";").repeated(10) + "\">";
    QTest::newRow("multiplying entities") << entities + "]>" + begin + "<text>&a9;</text>" + end;
    QTest::newRow("external style sheet") << R"(<?xml-stylesheet type="text/css" href="/etc/hostname"?>)" + begin + end;
    QTest::newRow("unknown target") << begin + R"(<use xlink:href="#nothing"/>)" + end;
    QTest::newRow("hidden word in a style") << begin + R"svg(<path style="fill:u\72l(a.svg)" d="M0 0h9v9z"/>)svg" + end;
    QTest::newRow("used marker") << begin + R"svg(<marker id="m"><path d="M0 0h9v9z"/></marker><path marker-mid="url(#m)" d="M0 0h9v9z"/>)svg" + end;
    QTest::newRow("used marker in a style") << begin + R"svg(<marker id="m"/><path style="marker-mid : url(#m)" d="M0 0h9v9z"/>)svg" + end;
    QTest::newRow("font") << begin + R"(<font id="f"><glyph unicode="a" d="M0 0h9v9z"/></font>)" + end;
    QTest::newRow("animation") << begin + R"(<path d="M0 0h9v9z"><animate attributeName="x"/></path>)" + end;
    QByteArray points = "0,0";
    QByteArray crossing = "M0 0";
    for (int i = 0; i < 12000; ++i) {
        points += ' ' + QByteArray::number(i % 45) + ',' + QByteArray::number(i % 7);
        if (i < 3000)
            crossing += 'L' + QByteArray::number(i * 17 % 45) + ' ' + QByteArray::number(i * 29 % 45);
    }
    QTest::newRow("copies of a long path") << begin + R"(<path id="p" d="M)" + points + R"("/>)" + QByteArray(R"(<use xlink:href="#p"/>)").repeated(300) + end;
    QTest::newRow("copies of a long polygon") << begin + R"(<polygon id="p" points=")" + points + R"("/>)" + QByteArray(R"(<use xlink:href="#p"/>)").repeated(300) + end;
    QTest::newRow("many crossing lines") << begin + R"(<path stroke="red" stroke-width="2" stroke-linejoin="round" d=")" + crossing + R"("/>)" + end;
    QTest::newRow("effect") << begin + R"(<filter id="f"/><path d="M0 0h9v9z"/>)" + end;
    QByteArray nested = begin + R"(<defs><path id="a0" d="M0 0h9v9z"/>)";
    for (int i = 1; i <= 30; ++i) {
        const QByteArray previous = QByteArray::number(i - 1);
        nested += "<g id=\"a" + QByteArray::number(i) + "\"><use xlink:href=\"#a" + previous + "\"/><use xlink:href=\"#a" + previous + "\"/></g>";
    }
    nested += R"(</defs><use xlink:href="#a30"/>)" + end;
    QTest::newRow("nested copies") << nested;
    QTest::newRow("nested copies with xml:id") << QByteArray(nested).replace(" id=", " xml:id=");
    QTest::newRow("copy of itself") << begin + R"(<g id="a"><use href="#a"/></g>)" + end;
    QTest::newRow("deep nesting") << begin + QByteArray("<g>").repeated(5000) + QByteArray("</g>").repeated(5000) + end;
    QTest::newRow("tiny dashes") << begin + R"(<path stroke="red" stroke-dasharray="0.0001" d="M0 0h9999"/>)" + end;
}

void TestAppearance::dangerousPiecesAreRejected()
{
    QFETCH(QByteArray, content);
    const QUrl folder = pieceFolder();
    QFile file(folder.toLocalFile() + "/wN.svg");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
    PieceSets sets;
    QElapsedTimer time;
    time.start();
    const QString problem = sets.importFolder(folder);
    QVERIFY2(problem.contains("Weißer Springer (wN)"), qPrintable(problem));
    // Before Qt Svg had a chance to load or draw anything
    QVERIFY(time.elapsed() < 1000);
}

void TestAppearance::harmlessPiecesAreAccepted()
{
    const QUrl folder = pieceFolder();
    QFile file(folder.toLocalFile() + "/wN.svg");
    QVERIFY(file.open(QIODevice::WriteOnly));
    // As drawing programs write them, with gradients, copies and notes of their own
    file.write(R"svg(<?xml version="1.0"?><!-- Created with a program --><!DOCTYPE svg [<!ENTITY ns "http://example.org/ns">]>
        <svg xmlns="http://www.w3.org/2000/svg" xmlns:i="&ns;" inkscape:export-filename="C:\Users\a\wN.png"
        xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape" id="svg1" viewBox="0 0 45 45">
        <metadata>none</metadata><defs><linearGradient id="a"><stop offset="0" stop-color="red"/></linearGradient>
        <linearGradient id="b" xlink:href="#a"/><path id="p" d="M9 9h9v9z"/>
        <marker id="unused" markerWidth="3"><path d="M0 0h1"/></marker></defs>
        <g inkscape:label="x" style="fill:url(#b);stroke-dasharray:none;marker:none;marker-start:none"><use xlink:href="#p" x="9"/><use xlink:href="#p"/></g></svg>)svg");
    file.close();
    PieceSets sets;
    QCOMPARE(sets.importFolder(folder), "");
}

void TestAppearance::importedPiecesSurviveRestart()
{
    const QUrl folder = pieceFolder();
    // Names in capital letters and PNG are fine, too.
    QFile::rename(folder.toLocalFile() + "/wK.svg", folder.toLocalFile() + "/WK.SVG");
    QFile::remove(folder.toLocalFile() + "/wQ.svg");
    QImage red(64, 64, QImage::Format_ARGB32);
    red.fill(Qt::red);
    QVERIFY(red.save(folder.toLocalFile() + "/wQ.png"));
    {
        AppWindow app;
        QCOMPARE(app.singleton<PieceSets>("PieceSets")->importFolder(folder), "");
        app.appearance()->setPieceSet("imported");
    }
    QVERIFY(QDir(folder.toLocalFile()).removeRecursively());
    AppWindow app;
    QVERIFY(app.open());
    QCOMPARE(app.window()->grabWindow().pixelColor(app.square("d1")), QColor(Qt::red));
    QVERIFY2(app.errors().isEmpty(), qPrintable(app.errors().join('\n')));
    app.appearance()->reset();
}

int main(int argc, char **argv)
{
    return runAppTest<TestAppearance>(argc, argv);
}
#include "tst_appearance.moc"
