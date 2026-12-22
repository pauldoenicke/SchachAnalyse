// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

void setApplicationInfo()
{
    QGuiApplication::setApplicationName(QStringLiteral("SchachAnalyse"));
    QGuiApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    // Lets Linux match the window to the .desktop file and its icon.
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_ID));
}

void loadWindow(QQmlApplicationEngine &engine)
{
    engine.loadFromModule("SchachAnalyse", "Main");
}
