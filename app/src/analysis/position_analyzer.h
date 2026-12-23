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
// it is needed, restarts it after a crash and remembers results.
//
// This is the only place in the app that creates an engine. The lock for games against a friend is therefore
// here: while it is set, there is no engine, and nothing gets past it.
class PositionAnalyzer : public QObject
{
    Q_OBJECT

public:
    using EngineFactory = std::function<std::unique_ptr<Engine>()>;

    PositionAnalyzer(EngineFactory createEngine, AnalysisCache cache, QObject *parent = nullptr);

    // Replaces a running search. Ends with exactly one finished() or failed(), unless it is replaced, cancelled
    // or locked. All signals arrive after returning.
    void analyze(const Position &position, const SearchSettings &settings);
    void cancel();
    // The result of an earlier search with the same settings. Only while the engine runs, because its version
    // decides whether the result still counts.
    std::optional<Analysis> remembered(const Position &position, const SearchSettings &settings);

    bool isLocked() const { return locked_; }
    // Ends the engine immediately. Afterwards analyze() does nothing until the lock is removed.
    void setLocked(bool locked);
    // Ends the engine. The next search asks for a new one, which may be a different one.
    void discardEngine();

signals:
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
    AnalysisCache cache_;
    std::unique_ptr<Engine> engine_;
    std::optional<Request> request_;
    quint64 lastRequest_ = 0;
    Engine::SearchId search_ = 0;
    int restarts_ = 0; // since the last result
    bool locked_ = false;
};
