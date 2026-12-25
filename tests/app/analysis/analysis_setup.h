// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/game_analysis.h"
#include "core/notation/pgn_reader.h"
#include "engine/uci/process_channel.h"
#include "engine/uci/uci_engine.h"

#include <QDeadlineTimer>
#include <QTest>

inline core::Game gameFromPgn(const QByteArray &pgn)
{
    core::PgnContent content = core::readPgn(pgn.toStdString());
    if (content.games.size() != 1)
        qFatal("Invalid PGN in test: %s", pgn.constData());
    return content.games.front();
}

// GameAnalysis with an engine program instead of the bundled one.
class AnalysisSetup
{
public:
    using Arguments = std::function<QStringList()>; // asked again for every start of the program

    explicit AnalysisSetup(const QString &program, Arguments arguments = [] { return QStringList(); },
                           const QString &cacheFile = {})
        : analyzers([this, program, arguments] {
              ++engines;
              return std::make_unique<UciEngine>([this, program, arguments](QObject *parent) {
                  ++starts;
                  return new ProcessChannel(program, arguments(), parent);
              });
          }, AnalysisCache(cacheFile, 1'000'000)),
          analysis(&session, &settings, &analyzers)
    {
        // Independent of the processor that runs the test
        settings.setProvider({.limits = {.threads = {1, 64}, .hashMb = {16, 2048}, .multiPv = {1, 5}}});
        settings.setThreads(1); // One engine, so that everything happens in a known order.
    }

    void useEngines(int count)
    {
        settings.setThreads(count);
        settings.setMemory(128);
        QCOMPARE(settings.gameEngines(), count);
    }
    bool waitFor(GameAnalysis::State state, int timeoutMs = 20'000)
    {
        // Not qWaitFor(), which sleeps for ten milliseconds between two looks. With a long game that is most of the time.
        const QDeadlineTimer deadline(timeoutMs);
        while (analysis.state() != state && !deadline.hasExpired()) {
            QCoreApplication::processEvents();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QTest::qSleep(1);
        }
        return analysis.state() == state;
    }
    MoveEvaluation move(int row) { return analysis.moves()->index(row).data(MoveEvaluationModel::EvaluationRole).value<MoveEvaluation>(); }

    int engines = 0;
    int starts = 0;
    GameSession session;
    AnalysisSettings settings;
    AnalyzerPool analyzers;
    GameAnalysis analysis;
};
