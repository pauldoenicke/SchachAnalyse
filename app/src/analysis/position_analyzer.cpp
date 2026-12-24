// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/position_analyzer.h"

#include <utility>

namespace {

constexpr int kMaxRestarts = 2;
// Longer lines are neither shown nor reliable.
constexpr qsizetype kMaxLineLength = 16;

Analysis shortened(Analysis analysis)
{
    for (Variation &variation : analysis.variations)
        variation.moves = variation.moves.first(qMin(variation.moves.size(), kMaxLineLength));
    return analysis;
}

} // namespace

PositionAnalyzer::PositionAnalyzer(EngineFactory createEngine, AnalysisCache *cache, QObject *parent)
    : QObject(parent), createEngine_(std::move(createEngine)), cache_(cache)
{
}

void PositionAnalyzer::analyze(const Position &position, const SearchSettings &settings)
{
    request_ = Request{position, settings, ++lastRequest_};
    restarts_ = 0;
    search_ = 0;

    if (!engine_) {
        engine_ = createEngine_();
        connect(engine_.get(), &Engine::loading, this, &PositionAnalyzer::loading);
        connect(engine_.get(), &Engine::updated, this, [this](Engine::SearchId search, const Analysis &analysis) {
            if (request_ && search == search_)
                emit updated(shortened(analysis));
        });
        connect(engine_.get(), &Engine::finished, this, [this](Engine::SearchId search, const Analysis &analysis) {
            if (request_ && search == search_)
                finish(shortened(analysis));
        });
        connect(engine_.get(), &Engine::searchFailed, this, [this](Engine::SearchId search, const EngineError &error) {
            // All other errors end the engine, which handleState() takes care of.
            if (request_ && search == search_ && error.code == EngineError::Code::InvalidPosition)
                fail(error);
        });
        // Queued, because the engine is still busy with the change when it reports it.
        connect(engine_.get(), &Engine::stateChanged, this, &PositionAnalyzer::handleState, Qt::QueuedConnection);
    }
    switch (engine_->state()) {
    case Engine::State::Stopped:
    case Engine::State::Failed: engine_->start(); break;
    case Engine::State::Starting: break;
    case Engine::State::Ready:
    case Engine::State::Searching: begin(); break;
    }
}

void PositionAnalyzer::cancel()
{
    request_.reset();
    search_ = 0;
    if (engine_)
        engine_->stop();
}

void PositionAnalyzer::discardEngine()
{
    cancel();
    if (engine_) {
        engine_->disconnect(this);
        engine_->setParent(this);
        engine_.release()->discard();
    }
}

std::optional<Analysis> PositionAnalyzer::remembered(const Position &position, const SearchSettings &settings) const
{
    if (!engine_ || (engine_->state() != Engine::State::Ready && engine_->state() != Engine::State::Searching))
        return std::nullopt;
    return cache_->find(cacheKey(position, settings));
}

QByteArray PositionAnalyzer::cacheKey(const Position &position, const SearchSettings &settings) const
{
    return AnalysisCache::key(engine_->identity(), settings.limit, clampOptions(settings.options, engine_->limits()).multiPv,
                              position);
}

void PositionAnalyzer::begin()
{
    if (const std::optional<Analysis> known = remembered(request_->position, request_->settings)) {
        engine_->stop();
        QMetaObject::invokeMethod(this, [this, known, number = request_->number] {
            if (request_ && request_->number == number)
                finish(*known);
        }, Qt::QueuedConnection);
        return;
    }
    engine_->setOptions(clampOptions(request_->settings.options, engine_->limits()));
    search_ = engine_->analyze(request_->position, request_->settings.limit);
}

void PositionAnalyzer::handleState(Engine::State state)
{
    // The report is queued, in the meantime the state may have changed again.
    if (!request_ || !engine_ || engine_->state() != state)
        return;
    if (state == Engine::State::Ready && search_ == 0) {
        emit started();
        // Whoever receives that may already have asked for something else.
        if (request_ && search_ == 0)
            begin();
    } else if (state == Engine::State::Failed) {
        search_ = 0;
        const EngineError error = engine_->error();
        const bool canRestart = error.code == EngineError::Code::Crashed || error.code == EngineError::Code::NotResponding;
        if (!canRestart || restarts_ == kMaxRestarts) {
            fail(error);
            return;
        }
        ++restarts_;
        engine_->start();
    }
}

void PositionAnalyzer::finish(const Analysis &analysis)
{
    search_ = 0;
    if (analysis.variations.isEmpty()) {
        fail({EngineError::Code::NotResponding, QStringLiteral("Search ended without a result")});
        return;
    }
    const Request request = *std::exchange(request_, std::nullopt);
    // If the time was up before, the result depends on how many threads were left over.
    if (analysis.depth >= request.settings.limit.depth.value_or(0))
        cache_->store(cacheKey(request.position, request.settings), analysis);
    emit finished(analysis);
}

void PositionAnalyzer::fail(const EngineError &error)
{
    search_ = 0;
    request_.reset();
    emit failed(error);
}
