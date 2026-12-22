// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/analysis_collector.h"
#include "engine/engine.h"

#include <atomic>
#include <memory>

namespace Stockfish {
class Engine;
}

// Drives the Engine class of Stockfish. Lives in its own thread because loading and
// reconfiguring take time. Results come from the search thread of Stockfish.
class StockfishRunner final : public QObject
{
    Q_OBJECT

public:
    StockfishRunner();
    ~StockfishRunner() override;

    // From any thread: only this search may keep running, 0 for none. Aborts others.
    void select(Engine::SearchId search);

    void load(const QString &networkFile);
    void search(Engine::SearchId search, const Position &position, const SearchLimit &limit,
                const EngineOptions &wishes);

signals:
    void loaded(const EngineIdentity &identity, const EngineLimits &limits);
    void loadFailed(const EngineError &error);
    void updated(Engine::SearchId search, const Analysis &analysis);
    void finished(Engine::SearchId search, const Analysis &analysis, const QString &bestMove);
    void searchFailed(Engine::SearchId search, const EngineError &error);

private:
    void connectCallbacks();
    void collect(const SearchLine &line);
    void setOptions(const EngineOptions &options);

    std::unique_ptr<Stockfish::Engine> m_stockfish;
    std::atomic<Stockfish::Engine *> m_stoppable = nullptr;
    std::atomic<Engine::SearchId> m_selected = 0;

    EngineLimits m_limits;
    std::optional<EngineOptions> m_options;

    // This thread writes both only while no search runs, afterwards they belong to the search thread.
    Engine::SearchId m_running = 0;
    AnalysisCollector m_collector;
};
