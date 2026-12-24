// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop_screenshots.h"

#include "analysis/game_analysis.h"
#include "dropped.h"

#include <QFile>

namespace {

constexpr char kSpanish[] = "[White \"Anna Beispiel\"]\n[Black \"Bernd Muster\"]\n\n1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 *";

QUrl write(const QTemporaryDir &folder, const QString &name, const char *content = kSpanish)
{
    QFile file(folder.filePath(name));
    if (file.open(QIODevice::WriteOnly))
        file.write(content);
    return QUrl::fromLocalFile(file.fileName());
}

} // namespace

void saveDesktop(Album &album)
{
    AppWindow &app = album.app();
    const QTemporaryDir folder;
    const QUrl gone = write(folder, QStringLiteral("Vereinsmeisterschaft 2024.pgn"));
    app.loadFile(gone);
    app.loadFile(write(folder, QStringLiteral("Tom & Jerry.pgn")));
    app.loadFile(write(folder, QStringLiteral("Eine Partie mit einem sehr langen Namen aus der dritten Runde des Stadtturniers.pgn")));
    const QUrl last = write(folder, QStringLiteral("Spanische Partie.pgn"));
    app.loadFile(last);

    for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
        for (const QSize &size : {QSize(1360, 860), QSize(480, 640)}) {
            for (const int textSize : {100, 200}) {
                album.setLook(mode, textSize);
                const QString suffix = QStringLiteral("-%1x%2-%3%4").arg(size.width()).arg(size.height()).arg(look, textSize == 200 ? "-text200" : "");
                album.save(QStringLiteral("window") + suffix, size);
                {
                    Dropped dropped(app.window(), {last});
                    dropped.enter();
                    album.save(QStringLiteral("drop") + suffix, size);
                    dropped.leave();
                }
                {
                    Dropped dropped(app.window(), {last, gone});
                    dropped.enter();
                    album.save(QStringLiteral("drop-refused") + suffix, size);
                    dropped.leave();
                }
                QTest::keyClick(app.window(), Qt::Key_D, Qt::AltModifier);
                QTest::qWait(250);
                for (int i = 0; i < 3; ++i)
                    QTest::keyClick(app.window(), Qt::Key_Down);
                QTest::keyClick(app.window(), Qt::Key_Right);
                album.save(QStringLiteral("menu-recent") + suffix, size);
                QTest::keyClick(app.window(), Qt::Key_Escape);
                QTest::keyClick(app.window(), Qt::Key_Escape);
                QTest::keyClick(app.window(), Qt::Key_N, Qt::AltModifier);
                album.save(QStringLiteral("menu-analysis") + suffix, size);
                QTest::keyClick(app.window(), Qt::Key_Escape);
            }
            album.setLook(mode);
            const QString suffix = QStringLiteral("-%1x%2-%3").arg(size.width()).arg(size.height()).arg(look);

            QFile::setPermissions(last.toLocalFile(), QFile::ReadOwner);
            app.drag("d2", "d4");
            QTest::keyClick(app.window(), Qt::Key_S, Qt::ControlModifier);
            album.save(QStringLiteral("save-failed") + suffix, size);
            app.session()->newGame();
            album.save(QStringLiteral("unsaved-file") + suffix, size);
            app.session()->confirmReplacement();
            QTest::qWait(250);
            QFile::setPermissions(last.toLocalFile(), QFile::ReadOwner | QFile::WriteOwner);

            app.loadFile(last);
            app.drag("d2", "d4");
            write(folder, QStringLiteral("Spanische Partie.pgn"), "1. e4 e5 *");
            QTest::keyClick(app.window(), Qt::Key_S, Qt::ControlModifier);
            album.save(QStringLiteral("overwrite-changed") + suffix, size);
            album.setLook(mode, 200);
            album.save(QStringLiteral("overwrite-changed") + suffix + QStringLiteral("-text200"), size);
            album.setLook(mode);
            QTest::keyClick(app.window(), Qt::Key_Escape);
            app.startOver();
            write(folder, QStringLiteral("Spanische Partie.pgn"));
            app.loadFile(write(folder, QStringLiteral("Turnier.pgn"), "[White \"Anna\"]\n\n1. e4 e5 *\n\n1. d4 d5 *"));
            app.loader()->choose(0);
            QTest::keyClick(app.window(), Qt::Key_S, Qt::ControlModifier);
            album.save(QStringLiteral("overwrite-several") + suffix, size);
            QTest::keyClick(app.window(), Qt::Key_Escape);
            QTest::qWait(250);

            app.openArguments({QStringLiteral("app"), folder.filePath(QStringLiteral("fehlt.pgn"))});
            app.waitForLoader();
            album.save(QStringLiteral("file-missing") + suffix, size, QStringLiteral("load"));
            auto *analysis = app.singleton<GameAnalysis>("GameAnalysis");
            app.loadFile(last);
            analysis->setLocked(true);
            app.loader()->loadFile(last);
            album.save(QStringLiteral("locked") + suffix, size);
            analysis->setLocked(false);
            app.loadFile(last);
        }
    }
    album.setLook(Appearance::Light);
}
