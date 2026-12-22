// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/embedded/embedded_engine.h"

#include "engine/embedded/stockfish_runner.h"

namespace {

// Apple gives new threads only 512 KB. Stockfish expects the stack of a main thread while loading
// and setting up, and creates its search threads with 8 MB itself.
constexpr uint stackSize = 8 * 1024 * 1024;

} // namespace

EmbeddedEngine::EmbeddedEngine(const QString &networkFile, QObject *parent)
    : Engine(parent)
    , m_networkFile(networkFile)
    , m_runner(std::make_unique<StockfishRunner>())
{
    connect(m_runner.get(), &StockfishRunner::loaded, this,
            [this](const EngineIdentity &identity, const EngineLimits &limits) {
                setIdentity(identity, limits);
                setReady();
            });
    connect(m_runner.get(), &StockfishRunner::loadFailed, this, &EmbeddedEngine::setFailed);
    connect(m_runner.get(), &StockfishRunner::updated, this, &EmbeddedEngine::reportUpdate);
    connect(m_runner.get(), &StockfishRunner::finished, this, &EmbeddedEngine::reportFinished);
    connect(m_runner.get(), &StockfishRunner::searchFailed, this, &EmbeddedEngine::reportFailure);

    m_thread.setStackSize(stackSize);
    m_runner->moveToThread(&m_thread);
    m_thread.start();
}

EmbeddedEngine::~EmbeddedEngine()
{
    m_runner->select(0);
    m_thread.quit();
    m_thread.wait();
}

void EmbeddedEngine::start()
{
    if (state() != State::Stopped && state() != State::Failed)
        return;
    setStarting();
    QMetaObject::invokeMethod(m_runner.get(), [runner = m_runner.get(), file = m_networkFile] {
        runner->load(file);
    });
}

void EmbeddedEngine::beginSearch(SearchId search, const Position &position, const SearchLimit &limit)
{
    m_runner->select(search);
    // Before Ready the limits are still unknown, so the runner clamps the options.
    QMetaObject::invokeMethod(
        m_runner.get(), [runner = m_runner.get(), search, position, limit, options = options()] {
            runner->search(search, position, limit, options);
        });
}

void EmbeddedEngine::endSearch()
{
    m_runner->select(0);
}
