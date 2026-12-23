// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include "analysis/analysis_settings.h"
#include "load/game_loader.h"
#include "pieces/piece_image_provider.h"
#include "pieces/piece_sets.h"
#include "settings/tinted_image_provider.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

void setApplicationInfo()
{
    QGuiApplication::setApplicationName(QStringLiteral("SchachAnalyse"));
    QGuiApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    // Both determine where the settings are stored.
    QGuiApplication::setOrganizationName(QStringLiteral("SchachAnalyse"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("pauldoenicke.github.io"));
    // Lets Linux match the window to the .desktop file and its icon.
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_ID));
}

void loadWindow(QQmlApplicationEngine &engine, const GameSourceSettings &sources, const EngineProvider &engines)
{
    engine.singletonInstance<AnalysisSettings *>("SchachAnalyse", "AnalysisSettings")->setProvider(engines);
    engine.singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader")->start(sources);
    const auto *pieces = engine.singletonInstance<PieceSets *>("SchachAnalyse", "PieceSets");
    engine.addImageProvider(QStringLiteral("pieces"), new PieceImageProvider(pieces));
    engine.addImageProvider(QStringLiteral("tinted"), new TintedImageProvider);
    engine.loadFromModule("SchachAnalyse", "Main");
}
