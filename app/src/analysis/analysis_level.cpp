// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analysis_level.h"

#include <QThread>

#include <algorithm>

using namespace std::chrono_literals;

namespace {

#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
constexpr bool kSparing = true; // battery and heat
#elif defined(Q_OS_WASM)
constexpr bool kSparing = true; // one thread in a slower engine
#else
constexpr bool kSparing = false;
#endif

} // namespace

EngineOptions defaultEngineOptions()
{
#ifdef Q_OS_WASM
    return {.threads = 1, .hashMb = 32, .multiPv = kGameVariations};
#else
    // More threads hardly help such short searches, and the user interface needs some, too.
    const int threads = std::clamp(QThread::idealThreadCount() / 2, 1, kSparing ? 2 : 4);
    return {.threads = threads, .hashMb = kSparing ? 32 : 128, .multiPv = kGameVariations};
#endif
}

EngineLimits offeredLimits()
{
#ifdef Q_OS_WASM
    constexpr int threads = 1;
#else
    const int threads = QThread::idealThreadCount();
#endif
    return {.threads = {1, threads}, .hashMb = {16, kSparing ? 256 : 2048}, .multiPv = {1, 5}};
}

SearchSettings searchSettings(AnalysisLevel level)
{
    SearchLimit limit;
    switch (level) {
    case AnalysisLevel::Fast: limit = {.depth = 12, .time = kSparing ? 200ms : 300ms}; break;
    case AnalysisLevel::Normal: limit = {.depth = 16, .time = kSparing ? 600ms : 1000ms}; break;
    case AnalysisLevel::Thorough: limit = {.depth = 20, .time = kSparing ? 2000ms : 4000ms}; break;
    }
    return {limit, defaultEngineOptions()};
}
