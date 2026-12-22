// SPDX-License-Identifier: GPL-3.0-or-later
#include "anwendung.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    benenneAnwendung();

    QQmlApplicationEngine engine;
    // Ohne Fenster liefe die App sonst unsichtbar weiter.
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    ladeFenster(engine);
    return app.exec();
}
