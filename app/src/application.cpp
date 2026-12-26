// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include "analysis/analysis_settings.h"
#include "friend/friend_game.h"
#include "game/session_keeper.h"
#ifdef Q_OS_ANDROID
#include "load/android_intents.h"
#include "settings/activity_background.h"
#endif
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
#include <QQuickWindow>

#include <algorithm>

void setApplicationInfo()
{
    QGuiApplication::setApplicationName(QStringLiteral("OwlMate"));
    QGuiApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    // Both determine where the settings are stored.
    QGuiApplication::setOrganizationName(QStringLiteral("OwlMate"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("pauldoenicke.github.io"));
    // Lets Linux match the window to the .desktop file and its icon.
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_ID));
}

void loadWindow(QQmlApplicationEngine &engine, const GameSourceSettings &sources, const EngineProvider &engines,
                const RoomWays &rooms, bool isPhone)
{
    engine.singletonInstance<AnalysisSettings *>("OwlMate", "AnalysisSettings")->setProvider(engines);
    // First, because it has to react when the lock is set.
    auto *loader = engine.singletonInstance<GameLoader *>("OwlMate", "GameLoader");
    loader->start(sources);
    auto *listener = new FileOpenListener(loader);
    // Before the window exists, so that nothing helps for a moment if a game is still running.
    engine.singletonInstance<FriendGame *>("OwlMate", "FriendGame")->start(rooms, isPhone);
    if (isPhone) {
        // Only now, so that a running game against a friend is on the board and has set the lock.
        engine.singletonInstance<SessionKeeper *>("OwlMate", "SessionKeeper")->restore();
        engine.setInitialProperties({{QStringLiteral("phone"), true}});
    }
    const auto *pieces = engine.singletonInstance<PieceSets *>("OwlMate", "PieceSets");
    engine.addImageProvider(QStringLiteral("pieces"), new PieceImageProvider(pieces));
    engine.addImageProvider(QStringLiteral("tinted"), new TintedImageProvider);
#ifdef ENGINE_UPDATES
    // Exists from the start, because it may look for a new version once a day.
    engine.singletonInstance<StockfishVersions *>("OwlMate", "StockfishVersions");
#endif
    engine.loadFromModule("OwlMate", "Main");
    // Whatever the system hands over comes last and takes the place of the last game, with the usual question.
    listener->start();
#ifdef Q_OS_ANDROID
    if (!engine.rootObjects().isEmpty())
        matchActivityBackground(qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()));
    receiveAndroidIntents(loader);
#endif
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
    engine.singletonInstance<GameLoader *>("OwlMate", "GameLoader")
        ->loadFile(isAddress ? QUrl(*file) : QUrl::fromLocalFile(QFileInfo(*file).absoluteFilePath()));
}
