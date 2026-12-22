// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/analysis_collector.h"

#include <cstdlib>

AnalysisCollector::AnalysisCollector(const Position &position, int multiPv)
    : m_whiteToMove(position.fen.contains(QLatin1String(" w ")) == (position.moves.size() % 2 == 0))
    , m_expected(multiPv)
{
}

std::optional<Analysis> AnalysisCollector::add(const SearchLine &line)
{
    std::optional<Analysis> complete;
    if (line.index == 1) {
        // Fewer variations than requested mean the position has no more legal moves.
        if (m_usable && m_current.variations.size() < m_expected) {
            m_expected = m_current.variations.size();
            m_complete = m_current;
            complete = m_complete;
        }
        m_current = {};
        // Bounds of the first variation jump a lot, the exact score follows.
        m_usable = !line.isBound;
    } else if (line.index != m_current.variations.size() + 1) {
        m_usable = false;
    }
    if (!m_usable)
        return complete;

    m_current.depth = line.index == 1 ? line.depth : m_current.depth;
    m_current.selectiveDepth = qMax(m_current.selectiveDepth, line.selectiveDepth);
    m_current.nodes = line.nodes;
    m_current.nodesPerSecond = line.nodesPerSecond;
    m_current.variations.append({scoreForWhite(line), line.moves});
    if (m_current.variations.size() >= m_expected) {
        m_expected = m_current.variations.size();
        m_complete = m_current;
        complete = m_complete;
    }
    return complete;
}

Analysis AnalysisCollector::finish()
{
    if (m_usable)
        m_complete = m_current;
    return m_complete;
}

Score AnalysisCollector::scoreForWhite(const SearchLine &line) const
{
    if (!line.isMate)
        return Centipawns{m_whiteToMove ? line.score : -line.score};
    // With 0 the side to move is already mated.
    return Mate{std::abs(line.score), (line.score > 0) == m_whiteToMove};
}
