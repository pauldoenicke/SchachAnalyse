// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_cache.h"
#include "analysis/position_analyzer.h"

#include <vector>

// Searches several positions at the same time, each one with its own engine, and remembers the results. The
// positions are told apart by the number of the engine, from 0. An engine is only created once it is needed.
//
// This is the only place in the app that creates engines, apart from the trial of a new version, which
// StockfishVersions ends. The lock for games against a friend is therefore here: while it is set, there is no engine,
// and nothing gets past it.
class AnalyzerPool : public QObject
{
    Q_OBJECT

public:
    AnalyzerPool(PositionAnalyzer::EngineFactory createEngine, AnalysisCache cache, QObject *parent = nullptr);
    // Waits until all engines have ended, at most as long as for one of them.
    ~AnalyzerPool() override;

    // Replaces a running search of this engine. Ends with exactly one finished() or failed(), unless it is
    // replaced, cancelled or locked. All signals arrive after returning.
    void analyze(const Position &position, const SearchSettings &settings, int engine = 0);
    void cancel(int engine);
    // The result of an earlier search with the same settings. Only while the first engine runs, because its
    // version decides whether the result still counts.
    std::optional<Analysis> remembered(const Position &position, const SearchSettings &settings) const;

    // Whether an engine has ever started. Until then, more than one would only repeat the same failure.
    bool isProven() const { return proven_; }
    // Ends all engines from this number on. Like everything here, it does not wait for them.
    void keepOnly(int engines);

    bool isLocked() const { return locked_; }
    // Ends all engines immediately. Afterwards analyze() does nothing until the lock is removed.
    void setLocked(bool locked);
    // Ends all engines. The next search asks for new ones, which may be different ones.
    void discardEngines();

signals:
    // Once for the first engine, see isProven()
    void proven();
    // Progress in bytes while the engine is being downloaded
    void loading(qint64 received, qint64 total);
    void updated(const Analysis &analysis, int engine);
    void finished(const Analysis &analysis, int engine);
    void failed(const EngineError &error, int engine);

private:
    const PositionAnalyzer::EngineFactory createEngine_;
    AnalysisCache cache_;
    std::vector<PositionAnalyzer *> analyzers_; // children of this object
    bool proven_ = false;
    bool locked_ = false;
};
