// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class Album;

// Pictures of the analysis in all states. Needs an album with a real Stockfish.
void saveAnalysis(Album &album);
// Needs an album without an engine.
void saveAnalysisProblems(Album &album);
