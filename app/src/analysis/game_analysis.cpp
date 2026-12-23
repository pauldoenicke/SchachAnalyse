// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/game_analysis.h"

#include "analysis/engine_error_text.h"
#include "analysis/engine_result.h"

#include <QElapsedTimer>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace {

const auto kLevelKey = QStringLiteral("analysis/level");
const auto kFollowsBoardKey = QStringLiteral("analysis/followsBoard");
constexpr int kBatchMs = 8; // half a frame
constexpr qint64 kCacheBytes = 8 * 1024 * 1024; // some hundred games

QString cacheFile()
{
#ifdef Q_OS_WASM
    return {}; // Files do not outlive the page there.
#else
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/analysis.cache");
#endif
}

} // namespace

GameAnalysis *GameAnalysis::create(QQmlEngine *engine, QJSEngine *)
{
    auto *session = engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession");
    auto *settings = engine->singletonInstance<AnalysisSettings *>("SchachAnalyse", "AnalysisSettings");
    auto *analyzer = new PositionAnalyzer([settings] { return settings->createEngine(); }, AnalysisCache(cacheFile(), kCacheBytes));
    auto *analysis = new GameAnalysis(session, settings, analyzer);
    analyzer->setParent(analysis);
    return analysis;
}

GameAnalysis::GameAnalysis(GameSession *session, AnalysisSettings *settings, PositionAnalyzer *analyzer, QObject *parent)
    : QObject(parent), session_(session), settings_(settings), analyzer_(analyzer)
{
    level_ = static_cast<Level>(std::clamp<int>(QSettings().value(kLevelKey, Normal).toInt(), Fast, Thorough));
    followsBoard_ = QSettings().value(kFollowsBoardKey, false).toBool();

    usedEngine_ = settings_->engine();

    connect(session_, &GameSession::gameChanged, this, [this] {
        resetIfReplaced();
        emit gameChanged();
    });
    // Queued, because a new game first reports its position and only then gameChanged(). Until then, the
    // results still belong to the old game.
    connect(session_, &GameSession::positionChanged, this, &GameAnalysis::handlePosition, Qt::QueuedConnection);
    connect(settings_, &AnalysisSettings::changed, this, [this] {
        resetIfReplaced();
        updatePosition();
        emit positionChanged();
        searchNext();
    });
    connect(settings_, &AnalysisSettings::engineChanged, this, &GameAnalysis::adoptChoice);
    connect(analyzer_, &PositionAnalyzer::loading, this, [this](qint64 received, qint64 total) {
        setDownload(total > 0 ? static_cast<double>(received) / static_cast<double>(total) : 0);
    });
    connect(analyzer_, &PositionAnalyzer::updated, this, &GameAnalysis::handleUpdate);
    connect(analyzer_, &PositionAnalyzer::finished, this, &GameAnalysis::handleResult);
    connect(analyzer_, &PositionAnalyzer::failed, this, &GameAnalysis::handleFailure);
    reset();
}

void GameAnalysis::setLevel(Level level)
{
    if (level == level_)
        return;
    resetIfReplaced();
    level_ = level;
    QSettings().setValue(kLevelKey, static_cast<int>(level));
    emit levelChanged();
    adoptChoice();
}

// Results of different levels or engines must not be mixed. What the user has already waited for stays until
// the next start.
void GameAnalysis::adoptChoice()
{
    resetIfReplaced();
    if (state_ == Idle || state_ == Running) {
        const bool wasRunning = state_ == Running;
        reset();
        if (wasRunning)
            start();
    }
    emit outdatedChanged();
}

void GameAnalysis::setFollowsBoard(bool follows)
{
    if (follows == followsBoard_)
        return;
    resetIfReplaced();
    followsBoard_ = follows;
    QSettings().setValue(kFollowsBoardKey, follows);
    updatePosition();
    emit followsBoardChanged();
    emit positionChanged();
    searchNext();
}

void GameAnalysis::start()
{
    resetIfReplaced();
    if (isLocked() || state_ == Running || (state_ == Finished && !isOutdated()))
        return;
    if (isOutdated()) {
        reset();
        // Somebody may have reacted to its signals.
        if (isLocked() || state_ != Idle)
            return;
    }
    failed_.reset();
    setState(Running);
    searchNext();
}

void GameAnalysis::pause()
{
    resetIfReplaced();
    if (state_ != Running)
        return;
    setState(Paused);
    searchNext();
}

void GameAnalysis::retry()
{
    resetIfReplaced();
    if (state_ == Failed) {
        start();
        return;
    }
    failed_.reset();
    setState(state_);
    searchNext();
}

int GameAnalysis::longestSeconds(Level level) const
{
    const auto perPosition = *searchSettings(static_cast<AnalysisLevel>(level)).limit.time;
    return static_cast<int>(std::chrono::ceil<std::chrono::seconds>(perPosition * positionCount()).count());
}

void GameAnalysis::setLocked(bool locked)
{
    if (locked == isLocked())
        return;
    analyzer_->setLocked(locked);
    reset();
    emit lockedChanged();
}

// Whoever receives a signal may read everything and call everything. That is why all values are final before
// the first signal, and why nothing relies on earlier values after a signal.
void GameAnalysis::reset()
{
    analyzer_->cancel();
    const bool wasOutdated = isOutdated();
    if (usedEngine_ != settings_->engine())
        analyzer_->discardEngine();
    usedLevel_ = level_;
    usedEngine_ = settings_->engine();
    shownStart_ = &session_->game().node(core::Game::kStart);
    searched_.reset();
    failed_.reset();
    results_.clear();
    details_.clear();
    accuracy_ = {};
    progressPending_ = false;
    const bool downloaded = std::exchange(download_, -1) >= 0;
    updatePosition();
    const bool stateChanges = state_ != Idle || !errorText_.isEmpty();
    state_ = Idle;
    errorText_.clear();

    moves_.show(session_->game());
    if (wasOutdated)
        emit outdatedChanged();
    if (downloaded)
        emit downloadChanged();
    if (stateChanges)
        emit stateChanged();
    emit progressChanged();
    emit positionChanged();
    searchNext();
}

// Others may hear about a new game first and call this object from there. The nodes of two games never have the
// same address, because the session creates the new one before it drops the old one.
void GameAnalysis::resetIfReplaced()
{
    if (shownStart_ != &session_->game().node(core::Game::kStart))
        reset();
}

// Interrupts a running search only if something more important has to be done.
void GameAnalysis::searchNext()
{
    while (!isLocked()) {
        const std::optional<Search> next = nextSearch();
        if (next) {
            if (const std::optional<core::Evaluation> end = core::evaluationAtEnd(session_->game(), next->node)) {
                storeResult(*next, toAnalysis(*end));
                continue;
            }
        } else if (state_ == Running) {
            setState(Finished);
            continue;
        }
        if (next == searched_)
            return;
        searched_ = next;
        if (next)
            analyzer_->analyze(enginePosition(session_->game(), next->node), settingsFor(*next));
        else
            analyzer_->cancel();
        return;
    }
}

SearchSettings GameAnalysis::settingsFor(const Search &search) const
{
    SearchSettings settings = searchSettings(static_cast<AnalysisLevel>(usedLevel_));
    settings.options = {.threads = settings_->threads(), .hashMb = settings_->memory(), .multiPv = search.variations};
    return settings;
}

std::optional<Analysis> GameAnalysis::knownWithoutEngine(const Search &search)
{
    if (const std::optional<core::Evaluation> end = core::evaluationAtEnd(session_->game(), search.node))
        return toAnalysis(*end);
    return analyzer_->remembered(enginePosition(session_->game(), search.node), settingsFor(search));
}

// A game that is opened again has hundreds of known positions. One turn of the event loop and one signal for
// each of them would take seconds.
void GameAnalysis::useRemembered()
{
    QElapsedTimer time;
    time.start();
    bundling_ = true;
    while (state_ == Running && time.elapsed() < kBatchMs) {
        const std::optional<Search> next = nextSearch();
        const std::optional<Analysis> analysis = next ? knownWithoutEngine(*next) : std::nullopt;
        if (!analysis)
            break;
        storeResult(*next, *analysis);
    }
    bundling_ = false;
    finishProgress();
}

std::optional<GameAnalysis::Search> GameAnalysis::nextSearch() const
{
    const NodeId shown = session_->currentNode();
    const std::vector<NodeId> &line = session_->game().mainLine();
    if ((followsBoard_ || state_ == Running || state_ == Finished) && shown != failed_) {
        if (!results_.contains(shown))
            return Search{shown, kGameVariations};
        if (followsBoard_ && !hasEnoughLines(shown))
            return Search{shown, settings_->lineCount()};
    }
    if (state_ != Running)
        return std::nullopt;
    // Backwards, because the engine still remembers the later positions when it evaluates the earlier ones.
    // Lichess does the same.
    const auto open = std::find_if(line.rbegin(), line.rend(), [this](NodeId id) { return !results_.contains(id); });
    return open == line.rend() ? std::nullopt : std::optional(Search{*open, kGameVariations});
}

bool GameAnalysis::hasEnoughLines(NodeId id) const
{
    const auto details = details_.constFind(id);
    return settings_->lineCount() <= (details == details_.cend() ? kGameVariations : details->first)
        || results_.value(id).variations.size() < kGameVariations; // There are no more legal moves.
}

const Analysis *GameAnalysis::known(NodeId id) const
{
    if (const auto details = details_.constFind(id); details != details_.cend())
        return &details->second;
    const auto result = results_.constFind(id);
    return result == results_.cend() ? nullptr : &*result;
}

void GameAnalysis::store(NodeId id, const Analysis &analysis)
{
    const bool shown = id == static_cast<NodeId>(session_->currentNode());
    results_.insert(id, analysis);
    if (shown)
        updatePosition();
    const std::vector<NodeId> &line = session_->game().mainLine();
    if (const auto found = std::ranges::find(line, id); found != line.end()) {
        moves_.setAnalysis(static_cast<int>(found - line.begin()), analysis);
        accuracy_ = moves_.accuracy();
        progressPending_ = true;
        if (!bundling_)
            finishProgress();
    }
    if (shown)
        emit positionChanged();
}

void GameAnalysis::storeResult(const Search &search, const Analysis &analysis)
{
    if (!results_.contains(search.node)) {
        store(search.node, analysis);
        return;
    }
    details_.insert(search.node, {search.variations, analysis});
    if (search.node == static_cast<NodeId>(session_->currentNode())) {
        updatePosition();
        emit positionChanged();
    }
}

void GameAnalysis::finishProgress()
{
    if (std::exchange(progressPending_, false))
        emit progressChanged();
}

void GameAnalysis::updatePosition()
{
    const NodeId shown = session_->currentNode();
    position_ = {};
    openingName_.clear();
    openingCode_.clear();
    if (isLocked())
        return;
    if (const Analysis *analysis = known(shown))
        setPosition(*analysis, true);
    if (const std::optional<core::Opening> opening = core::openingAt(session_->game(), shown)) {
        openingName_ = QString::fromUtf8(opening->name.data(), opening->name.size());
        openingCode_ = QString::fromUtf8(opening->eco.data(), opening->eco.size());
    }
}

void GameAnalysis::setPosition(const Analysis &analysis, bool complete)
{
    position_ = positionEvaluation(session_->game().node(session_->currentNode()).position, analysis, complete);
    position_.lines = position_.lines.first(qMin<qsizetype>(position_.lines.size(), settings_->lineCount()));
}

void GameAnalysis::setDownload(double share)
{
    if (share == download_)
        return;
    download_ = share;
    emit downloadChanged();
}

void GameAnalysis::setState(State state, const QString &errorText)
{
    if (state == state_ && errorText == errorText_)
        return;
    state_ = state;
    errorText_ = errorText;
    finishProgress();
    emit stateChanged();
}

void GameAnalysis::handlePosition()
{
    failed_.reset();
    updatePosition();
    if (state_ != Failed)
        setState(state_); // The error concerned the previous position.
    emit positionChanged();
    searchNext();
}

void GameAnalysis::handleUpdate(const Analysis &analysis)
{
    const bool downloaded = std::exchange(download_, -1) >= 0;
    const NodeId shown = session_->currentNode();
    // A search for more variations starts at the beginning, but does not replace what is already better.
    const Analysis *better = known(shown);
    const bool useful = searched_->node == shown && (!better || better->depth <= analysis.depth);
    if (useful)
        setPosition(analysis, false);
    if (downloaded)
        emit downloadChanged();
    if (useful)
        emit positionChanged();
}

void GameAnalysis::handleResult(const Analysis &analysis)
{
    const bool downloaded = std::exchange(download_, -1) >= 0;
    const Search search = *searched_;
    searched_.reset();
    storeResult(search, analysis);
    if (downloaded)
        emit downloadChanged();
    useRemembered();
    searchNext();
}

void GameAnalysis::handleFailure(const EngineError &error)
{
    qWarning("Analysis failed: %s", qPrintable(error.details));
    const bool downloaded = std::exchange(download_, -1) >= 0;
    failed_ = searched_ ? std::optional(searched_->node) : std::nullopt;
    searched_.reset();
    setState(state_ == Running ? Failed : state_, engineErrorText(error.code));
    if (downloaded)
        emit downloadChanged();
}
