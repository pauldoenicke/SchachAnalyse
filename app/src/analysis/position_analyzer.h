// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_cache.h"
#include "analysis/analysis_level.h"
#include "engine/engine.h"

#include <QObject>

#include <functional>
#include <memory>
#include <optional>

// Searches one position at a time and hides everything that can go wrong on the way: it starts the engine when
// it is needed, restarts it after a crash and remembers results. Only AnalyzerPool uses it.
class PositionAnalyzer : public QObject
{
    Q_OBJECT

public:
    using EngineFactory = std::function<std::unique_ptr<Engine>()>;

    // The cache must outlive this object.
    PositionAnalyzer(EngineFactory createEngine, AnalysisCache *cache, QObject *parent = nullptr);

    // Replaces a running search. Ends with exactly one finished() or failed(), unless it is replaced or cancelled.
    // All signals arrive after returning.
    void analyze(const Position &position, const SearchSettings &settings);
    void cancel();
    // The result of an earlier search with the same settings. Only while the engine runs, because its version
    // decides whether the result still counts.
    std::optional<Analysis> remembered(const Position &position, const SearchSettings &settings) const;

    // Ends the engine and the search without waiting for it. The next search asks for a new one, which may be a different one.
    void discardEngine();

signals:
    // The engine is ready, and remembered() works. The search begins right afterwards.
    void started();
    // Progress in bytes while the engine is being downloaded
    void loading(qint64 received, qint64 total);
    void updated(const Analysis &analysis);
    void finished(const Analysis &analysis);
    void failed(const EngineError &error);

private:
    struct Request
    {
        Position position;
        SearchSettings settings;
        quint64 number;
    };

    QByteArray cacheKey(const Position &position, const SearchSettings &settings) const;
    void begin();
    void handleState(Engine::State state);
    void finish(const Analysis &analysis);
    void fail(const EngineError &error);

    const EngineFactory createEngine_;
    AnalysisCache *const cache_;
    std::unique_ptr<Engine> engine_;
    std::optional<Request> request_;
    quint64 lastRequest_ = 0;
    Engine::SearchId search_ = 0;
    int restarts_ = 0; // since the last result
};
