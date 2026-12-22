// SPDX-License-Identifier: GPL-3.0-or-later
#include "anwendung.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    benenneAnwendung();

    QQmlApplicationEngine engine;
    // Without a window the app would otherwise keep running invisibly.
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    ladeFenster(engine);
    return app.exec();
}
