// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "app_window.h"
#include "engine/uci/installed_engines.h"
#include "stockfish/stockfish_versions.h"
#include "tests/engine/update/fake_github.h"

// The app with a small test engine as bundled Stockfish 19. Added versions are real files in the data of the app.
inline EngineProvider engineWithUpdates(std::function<QStringList()> arguments = [] { return QStringList(); })
{
    EngineProvider provider = engineProgram(QStringLiteral(TEST_ENGINE), std::move(arguments));
    provider.variants = engineVariants();
    provider.variants.first().version = QStringLiteral("19");
    provider.create = [bundled = provider.create](const QString &id) { return isEngineVersion(id) ? createEngine(id) : bundled(id); };
    return provider;
}

// As if the user had added this version earlier
inline void addInstalledVersion(const QString &version, const QByteArray &program)
{
    if (!QDir().mkpath(installedEnginesFolder() + u'/' + version))
        qFatal("No folder for the version");
    for (const auto &[path, content] : {std::pair(installedEngineProgram(version), program),
                                        std::pair(installedEngineLicense(version), QByteArray("GNU GENERAL PUBLIC LICENSE\n"))}) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("The version cannot be written.");
        file.write(content);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
}

class StockfishWindow : public AppWindow
{
public:
    explicit StockfishWindow(const FakeGitHub &github, std::function<QStringList()> arguments = [] { return QStringList(); })
        : AppWindow(withoutInternet(), engineWithUpdates(std::move(arguments)))
    {
        versions()->setSource(github.settings());
    }

    StockfishVersions *versions() { return singleton<StockfishVersions>("StockfishVersions"); }
    AnalysisSettings *settings() { return singleton<AnalysisSettings>("AnalysisSettings"); }
    GameAnalysis *analysis() { return singleton<GameAnalysis>("GameAnalysis"); }

    void showPage()
    {
        window()->setProperty("view", "stockfish");
        window()->grabWindow();
    }
    bool waitFor(StockfishVersions::State state)
    {
        const bool reached = waitUntil([&] { return versions()->state() == state; });
        window()->grabWindow();
        return reached;
    }
    // Chooses a button, wherever it is on the page
    bool press(const QString &text)
    {
        QQuickItem *button = itemWithText(text);
        if (!button)
            return false;
        button->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window(), Qt::Key_Space);
        window()->grabWindow();
        return true;
    }
};
