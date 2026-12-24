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

#if defined(Q_OS_IOS) || defined(Q_OS_WASM)
constexpr int kMaxEngines = 1; // It is part of the app there, or a download that would be loaded several times.
#else
constexpr int kMaxEngines = 64;
#endif

// These numbers decide about the results. After changing the hash, kFormat of AnalysisCache has to change, too.
constexpr int kGameHashMb = 16;
constexpr quint64 kFastNodes = 250'000;
constexpr quint64 kNormalNodes = 2'000'000;
constexpr quint64 kThoroughNodes = 6'000'000;

} // namespace

AnalysisLevel defaultLevel()
{
    return kSparing ? AnalysisLevel::Fast : AnalysisLevel::Normal;
}

EngineOptions defaultEngineOptions()
{
#ifdef Q_OS_WASM
    return {.threads = 1, .hashMb = 32, .multiPv = kGameVariations};
#else
    // The user interface needs some, too.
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

SearchSettings gameSearch(AnalysisLevel level)
{
    SearchLimit limit;
    switch (level) {
    case AnalysisLevel::Fast: limit.nodes = kFastNodes; break;
    case AnalysisLevel::Normal: limit.nodes = kNormalNodes; break;
    case AnalysisLevel::Thorough: limit.nodes = kThoroughNodes; break;
    }
    // With more threads, chance would decide which one finds something first.
    return {limit, {.threads = 1, .hashMb = kGameHashMb, .multiPv = kGameVariations}};
}

int gameEngines(const EngineOptions &available)
{
    return std::clamp(std::min(available.threads, available.hashMb / kGameHashMb), 1, kMaxEngines);
}

SearchLimit boardLimit(AnalysisLevel level)
{
    switch (level) {
    case AnalysisLevel::Fast: return {.depth = 12, .time = kSparing ? 200ms : 300ms};
    case AnalysisLevel::Normal: return {.depth = 16, .time = kSparing ? 600ms : 1000ms};
    case AnalysisLevel::Thorough: break;
    }
    return {.depth = 20, .time = kSparing ? 2000ms : 4000ms};
}
