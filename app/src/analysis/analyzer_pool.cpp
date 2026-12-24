// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analyzer_pool.h"

#include <utility>

AnalyzerPool::AnalyzerPool(PositionAnalyzer::EngineFactory createEngine, AnalysisCache cache, QObject *parent)
    : QObject(parent), createEngine_(std::move(createEngine)), cache_(std::move(cache))
{
}

AnalyzerPool::~AnalyzerPool()
{
    // First all of them, then the destructors wait.
    keepOnly(0);
}

void AnalyzerPool::analyze(const Position &position, const SearchSettings &settings, int engine)
{
    if (locked_)
        return;
    while (engine >= static_cast<int>(analyzers_.size())) {
        const int number = static_cast<int>(analyzers_.size());
        auto *analyzer = new PositionAnalyzer(createEngine_, &cache_, this);
        connect(analyzer, &PositionAnalyzer::started, this, [this] {
            if (!std::exchange(proven_, true))
                emit proven();
        });
        connect(analyzer, &PositionAnalyzer::loading, this, &AnalyzerPool::loading);
        connect(analyzer, &PositionAnalyzer::updated, this, [this, number](const Analysis &analysis) { emit updated(analysis, number); });
        connect(analyzer, &PositionAnalyzer::finished, this, [this, number](const Analysis &analysis) { emit finished(analysis, number); });
        connect(analyzer, &PositionAnalyzer::failed, this, [this, number](const EngineError &error) { emit failed(error, number); });
        analyzers_.push_back(analyzer);
    }
    analyzers_[engine]->analyze(position, settings);
}

void AnalyzerPool::cancel(int engine)
{
    if (engine < static_cast<int>(analyzers_.size()))
        analyzers_[engine]->cancel();
}

std::optional<Analysis> AnalyzerPool::remembered(const Position &position, const SearchSettings &settings) const
{
    return analyzers_.empty() ? std::nullopt : analyzers_.front()->remembered(position, settings);
}

void AnalyzerPool::keepOnly(int engines)
{
    for (int engine = engines; engine < static_cast<int>(analyzers_.size()); ++engine)
        analyzers_[engine]->discardEngine();
}

void AnalyzerPool::setLocked(bool locked)
{
    locked_ = locked;
    if (locked)
        discardEngines();
}

void AnalyzerPool::discardEngines()
{
    proven_ = false;
    keepOnly(0);
}
