// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

#include <QTest>

// Records what an engine reports about its searches.
class SearchLog : public QObject
{
public:
    struct Result {
        Engine::SearchId search;
        Analysis analysis;
        QString bestMove;
    };
    struct Failure {
        Engine::SearchId search;
        EngineError error;
    };

    explicit SearchLog(Engine *engine)
    {
        connect(engine, &Engine::stateChanged, this, [this](Engine::State state) { states << state; });
        connect(engine, &Engine::updated, this, [this](Engine::SearchId search, const Analysis &analysis) {
            updates << Result{search, analysis, {}};
        });
        connect(engine, &Engine::finished, this,
                [this](Engine::SearchId search, const Analysis &analysis, const QString &bestMove) {
                    results << Result{search, analysis, bestMove};
                });
        connect(engine, &Engine::searchFailed, this, [this](Engine::SearchId search, const EngineError &error) {
            failures << Failure{search, error};
        });
    }

    // Waits until a search has ended, no matter how.
    bool waitForEnd(int count = 1, int timeoutMs = 20'000) const
    {
        return QTest::qWaitFor([&] { return results.size() + failures.size() >= count; }, timeoutMs);
    }

    QList<Engine::State> states;
    QList<Result> updates;
    QList<Result> results;
    QList<Failure> failures;
};
