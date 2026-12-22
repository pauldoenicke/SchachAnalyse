// SPDX-License-Identifier: GPL-3.0-or-later
#include "anwendung.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

void benenneAnwendung()
{
    QGuiApplication::setApplicationName(QStringLiteral("SchachAnalyse"));
    QGuiApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    // Lets Linux match the window to the .desktop file and its icon.
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_ID));
}

void ladeFenster(QQmlApplicationEngine &engine)
{
    engine.loadFromModule("SchachAnalyse", "Main");
}
