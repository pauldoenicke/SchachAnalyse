// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/game_analysis.h"

#include "analysis/engine_error_text.h"
#include "analysis/engine_result.h"

#include <QElapsedTimer>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {

const auto kLevelKey = QStringLiteral("analysis/level");
const auto kFollowsBoardKey = QStringLiteral("analysis/followsBoard");
constexpr auto kProgressPause = std::chrono::milliseconds(50); // smooth for the eye, and cheap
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
    progressPause_.setSingleShot(true);
    progressPause_.setInterval(kProgressPause);
    connect(&progressPause_, &QTimer::timeout, this, &GameAnalysis::finishProgress);

    connect(session_, &GameSession::gameChanged, this, [this] {
        reset();
        emit gameChanged();
    });
    // Queued, because a new game first reports its position and only then gameChanged(). Until then, the
    // results still belong to the old game.
    connect(session_, &GameSession::positionChanged, this, &GameAnalysis::handlePosition, Qt::QueuedConnection);
    connect(settings_, &AnalysisSettings::changed, this, [this] {
        showPosition();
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
    level_ = level;
    QSettings().setValue(kLevelKey, static_cast<int>(level));
    emit levelChanged();
    adoptChoice();
}

// Results of different levels or engines must not be mixed. What the user has already waited for stays until
// the next start.
void GameAnalysis::adoptChoice()
{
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
    followsBoard_ = follows;
    QSettings().setValue(kFollowsBoardKey, follows);
    emit followsBoardChanged();
    showPosition();
    searchNext();
}

void GameAnalysis::start()
{
    if (isLocked() || state_ == Running || (state_ == Finished && !isOutdated()))
        return;
    if (isOutdated())
        reset();
    failed_.reset();
    setState(Running);
    searchNext();
}

void GameAnalysis::pause()
{
    if (state_ != Running)
        return;
    setState(Paused);
    searchNext();
}

void GameAnalysis::retry()
{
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

void GameAnalysis::reset()
{
    analyzer_->cancel();
    if (isOutdated()) {
        if (usedEngine_ != settings_->engine())
            analyzer_->discardEngine();
        usedLevel_ = level_;
        usedEngine_ = settings_->engine();
        emit outdatedChanged();
    }
    searched_.reset();
    failed_.reset();
    results_.clear();
    details_.clear();
    setDownload(-1);
    accuracy_ = {};
    moves_.show(session_->game());
    progressPending_ = true;
    setState(Idle);
    finishProgress();
    showPosition();
    searchNext();
}

// Interrupts a running search only if something more important has to be done.
void GameAnalysis::searchNext()
{
    if (isLocked())
        return;
    const std::optional<Search> next = nextSearch();
    if (!next && state_ == Running)
        setState(Finished);
    if (next == searched_)
        return;
    searched_ = next;
    if (!next) {
        analyzer_->cancel();
        return;
    }
    analyzer_->analyze(enginePosition(session_->game(), next->node), settingsFor(*next));
}

SearchSettings GameAnalysis::settingsFor(const Search &search) const
{
    SearchSettings settings = searchSettings(static_cast<AnalysisLevel>(usedLevel_));
    settings.options = {.threads = settings_->threads(), .hashMb = settings_->memory(), .multiPv = search.variations};
    return settings;
}

// A game that is opened again has hundreds of known positions. One turn of the event loop for each of them would
// take seconds.
void GameAnalysis::useRemembered()
{
    QElapsedTimer time;
    time.start();
    while (state_ == Running && time.elapsed() < kBatchMs) {
        const std::optional<Search> next = nextSearch();
        if (!next)
            return;
        const std::optional<Analysis> analysis =
            analyzer_->remembered(enginePosition(session_->game(), next->node), settingsFor(*next));
        if (!analysis)
            return;
        storeResult(*next, *analysis);
    }
}

std::optional<GameAnalysis::Search> GameAnalysis::nextSearch()
{
    const NodeId shown = session_->currentNode();
    const std::vector<NodeId> &line = session_->game().mainLine();
    if ((followsBoard_ || state_ == Running || state_ == Finished) && shown != failed_) {
        if (!isKnown(shown))
            return Search{shown, kGameVariations};
        if (followsBoard_ && !hasEnoughLines(shown))
            return Search{shown, settings_->lineCount()};
    }
    if (state_ != Running)
        return std::nullopt;
    // Backwards, because the engine still remembers the later positions when it evaluates the earlier ones.
    // Lichess does the same.
    const auto open = std::find_if(line.rbegin(), line.rend(), [this](NodeId id) { return !isKnown(id); });
    return open == line.rend() ? std::nullopt : std::optional(Search{*open, kGameVariations});
}

bool GameAnalysis::isKnown(NodeId id)
{
    if (results_.contains(id))
        return true;
    const std::optional<core::Evaluation> end = core::evaluationAtEnd(session_->game(), id);
    if (end)
        store(id, toAnalysis(*end));
    return end.has_value();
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
    results_.insert(id, analysis);
    const std::vector<NodeId> &line = session_->game().mainLine();
    if (const auto found = std::ranges::find(line, id); found != line.end()) {
        moves_.setAnalysis(static_cast<int>(found - line.begin()), analysis);
        accuracy_ = moves_.accuracy();
        announceProgress();
    }
    if (id == static_cast<NodeId>(session_->currentNode()))
        showPosition();
}

void GameAnalysis::storeResult(const Search &search, const Analysis &analysis)
{
    if (!results_.contains(search.node)) {
        store(search.node, analysis);
        return;
    }
    details_.insert(search.node, {search.variations, analysis});
    if (search.node == static_cast<NodeId>(session_->currentNode()))
        showPosition();
}

void GameAnalysis::announceProgress()
{
    progressPending_ = true;
    if (!progressPause_.isActive())
        finishProgress();
}

void GameAnalysis::finishProgress()
{
    if (!progressPending_)
        return;
    progressPending_ = false;
    progressPause_.start();
    emit progressChanged();
}

void GameAnalysis::showPosition()
{
    const NodeId shown = session_->currentNode();
    position_ = {};
    openingName_.clear();
    openingCode_.clear();
    if (!isLocked()) {
        if (const Analysis *analysis = known(shown))
            setPosition(*analysis, true);
        if (const std::optional<core::Opening> opening = core::openingAt(session_->game(), shown)) {
            openingName_ = QString::fromUtf8(opening->name.data(), opening->name.size());
            openingCode_ = QString::fromUtf8(opening->eco.data(), opening->eco.size());
        }
    }
    emit positionChanged();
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
    if (state_ != Failed)
        setState(state_); // The error concerned the previous position.
    showPosition();
    searchNext();
}

void GameAnalysis::handleUpdate(const Analysis &analysis)
{
    setDownload(-1);
    const NodeId shown = session_->currentNode();
    if (searched_->node != shown)
        return;
    // A search for more variations starts at the beginning, but does not replace what is already better.
    if (const Analysis *better = known(shown); better && better->depth > analysis.depth)
        return;
    setPosition(analysis, false);
    emit positionChanged();
}

void GameAnalysis::handleResult(const Analysis &analysis)
{
    setDownload(-1);
    const Search search = *searched_;
    searched_.reset();
    storeResult(search, analysis);
    useRemembered();
    searchNext();
}

void GameAnalysis::handleFailure(const EngineError &error)
{
    qWarning("Analysis failed: %s", qPrintable(error.details));
    setDownload(-1);
    failed_ = searched_ ? std::optional(searched_->node) : std::nullopt;
    searched_.reset();
    setState(state_ == Running ? Failed : state_, engineErrorText(error.code));
}
