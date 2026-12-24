// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/engine.h"

#include "engine/position_check.h"

#include <algorithm>

EngineOptions clampOptions(const EngineOptions &options, const EngineLimits &limits)
{
    const auto clamp = [](int value, const OptionRange &range) {
        return std::clamp(value, range.minimum, range.maximum);
    };
    return {clamp(options.threads, limits.threads), clamp(options.hashMb, limits.hashMb),
            clamp(options.multiPv, limits.multiPv)};
}

Engine::State Engine::state() const
{
    return m_base == State::Ready && m_search ? State::Searching : m_base;
}

void Engine::discard()
{
    disconnect();
    deleteLater();
}

Engine::SearchId Engine::analyze(const Position &position, const SearchLimit &limit)
{
    const bool replacesSearch = m_search != 0;
    const SearchId search = ++m_lastSearch;
    m_search = search;

    std::optional<EngineError> error;
    if (m_base == State::Stopped || m_base == State::Failed)
        error = {EngineError::Code::NotRunning, QStringLiteral("Engine is not running")};
    else if (const std::optional<QString> problem = positionProblem(position))
        error = {EngineError::Code::InvalidPosition, *problem};

    if (!error) {
        beginSearch(search, position, limit);
    } else {
        if (replacesSearch)
            endSearch();
        // Only after returning, before that the caller does not know the number of the search.
        QMetaObject::invokeMethod(
            this, [this, search, error = *error] { reportFailure(search, error); },
            Qt::QueuedConnection);
    }
    publishState();
    return search;
}

void Engine::stop()
{
    if (m_search)
        endSearch();
}

void Engine::setIdentity(const EngineIdentity &identity, const EngineLimits &limits)
{
    m_identity = identity;
    m_limits = limits;
}

void Engine::setStarting()
{
    m_base = State::Starting;
    publishState();
}

void Engine::setReady()
{
    m_base = State::Ready;
    publishState();
}

void Engine::setFailed(const EngineError &error)
{
    m_base = State::Failed;
    m_error = error;
    const SearchId search = m_search;
    publishState();
    reportFailure(search, error);
}

void Engine::reportUpdate(SearchId search, const Analysis &analysis)
{
    if (search && search == m_search)
        emit updated(search, analysis);
}

void Engine::reportFinished(SearchId search, const Analysis &analysis, const QString &bestMove)
{
    if (!search || search != m_search)
        return;
    m_search = 0;
    emit finished(search, analysis, bestMove);
    // Afterwards, because receivers often start the next search right away.
    publishState();
}

void Engine::reportFailure(SearchId search, const EngineError &error)
{
    if (!search || search != m_search)
        return;
    m_search = 0;
    emit searchFailed(search, error);
    publishState();
}

void Engine::publishState()
{
    if (m_published == state())
        return;
    m_published = state();
    emit stateChanged(m_published);
}
