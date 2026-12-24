// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include "analysis/analysis_settings.h"
#include "friend/friend_game.h"
#include "load/file_open_listener.h"
#include "load/game_loader.h"
#include "pieces/piece_image_provider.h"
#include "pieces/piece_sets.h"
#include "settings/tinted_image_provider.h"
#ifdef ENGINE_UPDATES
#include "stockfish/stockfish_versions.h"
#endif

#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include <algorithm>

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

void loadWindow(QQmlApplicationEngine &engine, const GameSourceSettings &sources, const EngineProvider &engines,
                const RoomWays &rooms)
{
    engine.singletonInstance<AnalysisSettings *>("SchachAnalyse", "AnalysisSettings")->setProvider(engines);
    // First, because it has to react when the lock is set.
    engine.singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader")->start(sources);
    // Before the window exists, so that nothing helps for a moment if a game is still running.
    engine.singletonInstance<FriendGame *>("SchachAnalyse", "FriendGame")->start(rooms);
    const auto *pieces = engine.singletonInstance<PieceSets *>("SchachAnalyse", "PieceSets");
    engine.addImageProvider(QStringLiteral("pieces"), new PieceImageProvider(pieces));
    engine.addImageProvider(QStringLiteral("tinted"), new TintedImageProvider);
#ifdef ENGINE_UPDATES
    // Exists from the start, because it may look for a new version once a day.
    engine.singletonInstance<StockfishVersions *>("SchachAnalyse", "StockfishVersions");
#endif
    engine.loadFromModule("SchachAnalyse", "Main");
    new FileOpenListener(engine.singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader"));
}

void openArguments(QQmlApplicationEngine &engine, const QStringList &arguments)
{
    // Options may precede the file.
    const QStringList given = arguments.mid(1);
    const auto file = std::ranges::find_if(given, [](const QString &argument) { return !argument.isEmpty() && !argument.startsWith(u'-'); });
    if (file == given.cend())
        return;
    // Some programs pass an address instead of a path.
    const bool isAddress = file->startsWith(QStringLiteral("file://"), Qt::CaseInsensitive);
    engine.singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader")
        ->loadFile(isAddress ? QUrl(*file) : QUrl::fromLocalFile(QFileInfo(*file).absoluteFilePath()));
}
