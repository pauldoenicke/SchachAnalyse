// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"
#ifdef Q_OS_MACOS
#include "menu/mac_menu_names.h"
#endif
#include "settings/old_name_takeover.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    setApplicationInfo();
    OldNameTakeover().run();
#ifdef Q_OS_MACOS
    MacMenuNames menuNames;
    QCoreApplication::installTranslator(&menuNames);
#endif

    QQmlApplicationEngine engine;
    // Without a window the app would otherwise keep running invisibly.
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    loadWindow(engine);
    openArguments(engine, QCoreApplication::arguments());
    return app.exec();
}
