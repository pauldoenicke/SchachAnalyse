// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/analysis.h"
#include "engine/search_line.h"

// Combines the lines of a search into complete snapshots and converts scores to White's point of
// view.
class AnalysisCollector
{
public:
    AnalysisCollector() = default;
    AnalysisCollector(const Position &position, int multiPv);

    // Returns a snapshot once all variations of a depth have arrived.
    std::optional<Analysis> add(const SearchLine &line);
    // Last snapshot at the end of the search.
    Analysis finish();

private:
    Score scoreForWhite(const SearchLine &line) const;

    bool m_whiteToMove = true;
    qsizetype m_expected = 1;
    bool m_usable = false; // All variations so far have arrived, the first with an exact score.
    Analysis m_current;
    Analysis m_complete;
};
